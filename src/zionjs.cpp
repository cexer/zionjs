#include "zionjs.h"
#include "wke_host.h"
#include "zui-template.h"
#include "pugixml.hpp"
#include <objbase.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
struct ZionWindow {
    DWORD thread = GetCurrentThreadId();
    WkeHost host;
    ZuiTemplate::CacheStatus cache{};
    bool running = false, creating = true;
    std::string pageError;
};

namespace {
thread_local char last[2048]{};
std::atomic<ZionWindow*> current{nullptr};
void fail(const char* message) { strncpy_s(last, message, _TRUNCATE); }
bool valid(ZionWindow* w) {
    if (w && current.load()==w && w->thread==GetCurrentThreadId()) return true;
    fail("Invalid window or wrong thread");
    return false;
}
fs::path moduleDir() {
    HMODULE dll{};
    wchar_t buf[32768];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&ZionCreate), &dll))
        throw std::runtime_error("Cannot locate zionjs.dll");
    auto len=GetModuleFileNameW(dll,buf,_countof(buf));
    if (!len || len>=_countof(buf)) throw std::runtime_error("Invalid module path");
    return fs::path(buf).parent_path();
}
std::string read(const fs::path& path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    auto len=f.tellg();
    if (len<=0 || len>4*1024*1024) throw std::runtime_error("Missing or invalid resource: "+path.u8string());
    std::string text(static_cast<size_t>(len),'\0');
    if (!f.seekg(0).read(text.data(),text.size()) || text.find('\0')!=std::string::npos ||
        !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0))
        throw std::runtime_error("Cannot read UTF-8: "+path.u8string());
    return text;
}
fs::path localFile(const fs::path& root,const std::string& name,const char* suffix) {
    auto rel=fs::u8path(name);
    if (rel.has_root_path() || name.find(':')!=std::string::npos || rel.extension()!=suffix)
        throw std::runtime_error("Expected a relative local path: "+name);
    auto path=root;
    for (const auto& part:rel) {
        path/=part;
        if (part==".." || part=="." || part.empty() || fs::is_symlink(path))
            throw std::runtime_error("Invalid resource path: "+name);
    }
    auto resolved=fs::weakly_canonical(path).lexically_relative(fs::canonical(root));
    if (resolved.empty() || *resolved.begin()=="..") throw std::runtime_error("Resource outside its directory");
    return path;
}
// Only expand ZUT's local script and stylesheet tags. Never scan injected bytes again.
std::string inlineAssets(const fs::path& bin,const fs::path& app,const std::string& html) {
    const std::string js="<script src=\"", css="<link rel=\"stylesheet\" href=\"";
    std::string result;
    size_t pos=0;
    for (;;) {
        auto at=std::min(html.find(js,pos),html.find(css,pos));
        if (at==std::string::npos) return result+html.substr(pos);
        bool script=html.compare(at,js.size(),js)==0;
        auto begin=at+(script?js:css).size();
        auto quote=html.find('"',begin);
        std::string end=script?"\"></script>":"\">";
        if (quote==std::string::npos || html.compare(quote,end.size(),end)!=0)
            throw std::runtime_error("Malformed local asset tag");
        auto name=html.substr(begin,quote-begin);
        // zion/ is reserved for the runtime. User assets are relative to the XML.
        auto file=localFile(name.rfind("zion/",0)==0 ? bin : app,name,script?".js":".css");
        auto bytes=read(file);
        auto tag=script?"script":"style";
        std::string close=std::string("</")+tag;
        std::string lower=bytes;
        for (char& ch:lower) if (ch>='A' && ch<='Z') ch+='a'-'A';
        if (lower.find(close)!=std::string::npos || result.size()+bytes.size()>16*1024*1024)
            throw std::runtime_error("Unsafe inline asset or document too large: "+file.u8string());
        result.append(html,pos,at-pos);
        result+="<"+std::string(tag)+">\n"+bytes+"\n"+close+">";
        pos=quote+end.size();
    }
}
}

uint32_t ZionVersion(void) { return 0x00010000; }
const char* ZionLastError(void) { return last; }
ZionWindow* ZionCreate(const ZionOptions* opt) {
    last[0]=0;
    if (!opt || opt->size!=sizeof(*opt) || !opt->entry) { fail("Invalid ZionOptions"); return nullptr; }
    if (current.load()) { fail("An instance already exists"); return nullptr; }
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) { fail("Use an STA thread"); return nullptr; }
    bool reserved=false;
    try {
        auto w=std::make_unique<ZionWindow>();
        ZionWindow* empty=nullptr;
        if (!current.compare_exchange_strong(empty,w.get())) throw std::runtime_error("One active WKE window per process");
        reserved=true;
        auto bin=moduleDir();
        auto root=bin/L"zion";
        auto xml=localFile(bin,opt->entry,".xml");
        auto layout=read(xml);
        auto cache=xml;
        cache.replace_extension(L".html");
        std::string controls, error, html;
        if (!ZuiTemplate::loadComponents((root/L"zui-components").wstring(),controls,error) ||
            !ZuiTemplate::document(cache.wstring(),read(root/L"zui-template.lua"),controls,layout,html,w->cache,error))
            throw std::runtime_error(error);
        pugi::xml_document doc;
        doc.load_buffer(layout.data(),layout.size(),pugi::parse_default,pugi::encoding_utf8);
        auto el=doc.child(L"zui-window");
        if (!el) throw std::runtime_error("Expected a zui-window root");
        HostConfig cfg{(bin/L"wke.dll").wstring(),el.attribute(L"title").as_string(L"ZionJS"),
                       opt->width?opt->width:840,opt->height?opt->height:560,
                       opt->min_width?opt->min_width:400,opt->min_height?opt->min_height:300,opt->classic!=0};
        if (cfg.minWidth<1 || cfg.minHeight<1 || cfg.width<cfg.minWidth || cfg.height<cfg.minHeight ||
            cfg.width>8192 || cfg.height>8192) throw std::runtime_error("Invalid window dimensions");
        auto dispatch=[win=w.get(),cb=opt->on_message,user=opt->user](const std::string& method,const std::string& args)->std::string {
            if (method=="zion.error") {win->pageError=args;return "{}";}
            const char* reply=cb?cb(win,method.c_str(),args.c_str(),user):nullptr;
            return reply?reply:"{\"ok\":false,\"error\":\"Unknown command\"}";
        };
        if (!w->host.create(cfg,inlineAssets(bin,xml.parent_path(),html),dispatch)) throw std::runtime_error("WKE initialization failed");
        w->creating=false;
        return w.release();
    } catch(const std::exception& e) {fail(e.what());}
      catch(...) {fail("ZionCreate failed");}
    if (reserved) current=nullptr;
    CoUninitialize();
    return nullptr;
}
void* ZionGetHWND(ZionWindow* w) {return valid(w)?w->host.hwnd():nullptr;}
const char* ZionCacheState(ZionWindow* w) {
    if (!valid(w)) return nullptr;
    using S=ZuiTemplate::CacheStatus;
    return w->cache==S::Hit?"hit":w->cache==S::Written?"written":"memory";
}
int ZionRun(ZionWindow* w) {
    if (!valid(w)) return -1;
    if (w->creating || w->running) { fail("Reentrant ZionRun"); return -1; }
    w->running=true;
    auto start=GetTickCount64();
    MSG msg{};
    int result=-1;
    for (;;) {
        if (w->host.closed()) {result=0;break;}
        if (w->host.failed()) {fail("WKE load failed or navigation blocked");break;}
        if (!w->pageError.empty()) {fail(w->pageError.c_str());break;}
        if (!w->host.ready() && GetTickCount64()-start>10000) {fail("Document ready timeout");break;}
        int status=GetMessageW(&msg,nullptr,0,0);
        if (status<=0) {
            if (status==0) { PostQuitMessage(static_cast<int>(msg.wParam)); result=0; }
            else fail("GetMessage failed");
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    w->running=false;
    return result;
}
int ZionPost(ZionWindow* w,const char* event,const char* json) {
    if (!valid(w)) return 0;
    if (!event || !*event || !json || w->host.closed() || w->host.failed()) { fail("Invalid event or closed document"); return 0; }
    try {w->host.push(event,json); return 1;} catch(...) {fail("Cannot queue event");return 0;}
}
int ZionClose(ZionWindow* w) {
    return valid(w) && PostMessageW(w->host.hwnd(),WM_CLOSE,0,0);
}
int ZionDestroy(ZionWindow* w) {
    if (!valid(w)) return 0;
    if (w->creating || w->running) { fail("Close before destroying the window"); return 0; }
    delete w;
    current=nullptr;
    CoUninitialize();
    return 1;
}
