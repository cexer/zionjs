#include "zionjs.h"
#include "wke_host.h"
#include "zui-template.h"
#include "pugixml.hpp"
extern "C" {
#include "lua.h"
}
#include <objbase.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <charconv>

namespace fs = std::filesystem;
using LuaOwner = std::unique_ptr<lua_State,decltype(&lua_close)>;
struct ZionWindow {
    LuaOwner lua{ZuiTemplate::createState(),lua_close};
    WkeHost host;
    ZuiTemplate::CacheStatus cache{};
    bool creating=true, closing=false;
    ULONGLONG started=0;
    std::string pageError;
};

namespace {
thread_local char last[2048]{};
thread_local std::string parsed;
std::atomic<DWORD> uiThread{0};
std::vector<ZionWindow*> windows;
bool running=false;
bool creating=false;
int callbacks=0;
SRWLOCK loopLock=SRWLOCK_INIT;
HANDLE stopEvent=nullptr;
void fail(const char* message) { strncpy_s(last,message,_TRUNCATE); }
bool claimThread() {
    DWORD expected=0, tid=GetCurrentThreadId();
    if (uiThread.compare_exchange_strong(expected,tid) || expected==tid) return true;
    fail("Windows must share one STA thread");
    return false;
}
bool exists(ZionWindow* w) {
    return uiThread==GetCurrentThreadId() && w &&
           std::find(windows.begin(),windows.end(),w)!=windows.end();
}
bool valid(ZionWindow* w) {
    if (exists(w) && !w->closing && !w->host.closed()) return true;
    fail("Invalid window or wrong thread");
    return false;
}
void release(ZionWindow* w) {
    windows.erase(std::find(windows.begin(),windows.end(),w));
    delete w;
    CoUninitialize();
    if (windows.empty() && !running && !creating) uiThread=0;
}
fs::path moduleDir() {
    HMODULE dll{};
    wchar_t buf[32768];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&zionCreateWindow), &dll))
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
        bool theme=!script && name.rfind("zion/themes/",0)==0;
        result+="<"+std::string(tag)+(theme?" id=\"zion-theme\"":"")+">\n"+bytes+"\n"+close+">";
        pos=quote+end.size();
    }
}
int dimension(pugi::xml_node el,const wchar_t* attr,int fallback) {
    auto value=el.attribute(attr);
    if (!value) return fallback;
    std::string text=pugi::as_utf8(value.value());
    if (text.size()>2 && text.substr(text.size()-2)=="px") text.resize(text.size()-2);
    int n=0;
    auto result=std::from_chars(text.data(),text.data()+text.size(),n);
    if (result.ec!=std::errc{} || result.ptr!=text.data()+text.size() || n<1 || n>8192)
        throw std::runtime_error("Invalid zui-window "+pugi::as_utf8(attr));
    return n;
}
std::string themeCss(const fs::path& bin,const std::string& name) {
    if (name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
        throw std::runtime_error("Invalid theme name");
    auto css=read(localFile(bin,"zion/themes/"+name+".css",".css"));
    return css;
}
std::string parse(const fs::path& bin,const std::string& xml,lua_State* state,
                  const fs::path* cache=nullptr,ZuiTemplate::CacheStatus* status=nullptr) {
    if (!state) throw std::runtime_error("LuaJIT state allocation failed");
    auto root=bin/L"zion";
    std::string controls,html,error;
    if (!ZuiTemplate::loadComponents((root/L"zui-components").wstring(),controls,error))
        throw std::runtime_error(error);
    auto engine=read(root/L"zui-template.lua");
    bool ok=cache ? ZuiTemplate::document(state,cache->wstring(),engine,controls,xml,html,*status,error)
                  : ZuiTemplate::render(state,engine,controls,xml,html,error);
    if (!ok) throw std::runtime_error(error);
    return html;
}
const char* parseOnly(const char* input,bool file) {
    last[0]=0;
    try {
        if (!input || !*input) throw std::runtime_error("Empty template");
        auto bin=moduleDir();
        LuaOwner vm(ZuiTemplate::createState(),lua_close);
        parsed=parse(bin,file?read(localFile(bin,input,".xml")):std::string(input),vm.get());
        return parsed.c_str();
    } catch(const std::exception& e) {fail(e.what());}
      catch(...) {fail("Template parsing failed");}
    return nullptr;
}
}

uint32_t zionGetVersion(void) {return 0x00020000;}
const char* zionGetLastError(void) {return last;}
const char* zionParseTemplate(const char* xml) {return parseOnly(xml,false);}
const char* zionParseTemplateFile(const char* entry) {return parseOnly(entry,true);}

ZionWindow* zionCreateWindow(const ZionWindowOptions* opt) {
    last[0]=0;
    if (!opt || opt->size!=sizeof(*opt) || !opt->entry) {fail("Invalid ZionWindowOptions");return nullptr;}
    if (!claimThread()) return nullptr;
    if (creating) {fail("Recursive window creation");return nullptr;}
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) {
        if (windows.empty() && !running) uiThread=0;
        fail("Use an STA thread");return nullptr;
    }
    creating=true;
    try {
        auto w=std::make_unique<ZionWindow>();
        auto bin=moduleDir();
        auto xml=localFile(bin,opt->entry,".xml");
        auto layout=read(xml);
        pugi::xml_document doc;
        auto result=doc.load_buffer(layout.data(),layout.size(),pugi::parse_default,pugi::encoding_utf8);
        if (!result) throw std::runtime_error(result.description());
        auto el=doc.child(L"zui-window");
        if (!el) throw std::runtime_error("Expected a zui-window root");
        HostConfig cfg{(bin/L"wke.dll").wstring(),el.attribute(L"title").as_string(L"ZionJS"),
                       dimension(el,L"width",840),dimension(el,L"height",560),
                       dimension(el,L"min-width",400),dimension(el,L"min-height",300)};
        if (cfg.width<cfg.minWidth || cfg.height<cfg.minHeight)
            throw std::runtime_error("Window dimensions smaller than minimum");
        auto cache=xml;
        cache.replace_extension(L".html");
        auto html=parse(bin,layout,w->lua.get(),&cache,&w->cache);
        auto dispatch=[win=w.get(),bin,cb=opt->onMessage,user=opt->user](const std::string& method,const std::string& args)->std::string {
            if (method=="zion.error") {win->pageError=args;return "{}";}
            if (method=="window.readTheme") return themeCss(bin,args);
            if (win->closing) return "{}";
            struct Guard {Guard(){++callbacks;} ~Guard(){--callbacks;}} guard;
            const char* reply=cb?cb(win,method.c_str(),args.c_str(),user):nullptr;
            return reply?reply:"{\"ok\":false,\"error\":\"Unknown command\"}";
        };
        auto page=inlineAssets(bin,xml.parent_path(),html);
        windows.push_back(w.get());
        try {
            if (!w->host.create(cfg,std::move(page),dispatch)) throw std::runtime_error("WKE initialization failed");
        } catch (...) {windows.pop_back();throw;}
        w->started=GetTickCount64();
        w->creating=creating=false;
        return w.release();
    } catch(const std::exception& e) {fail(e.what());}
      catch(...) {fail("zionCreateWindow failed");}
    CoUninitialize();
    creating=false;
    if (windows.empty() && !running) uiThread=0;
    return nullptr;
}
void* zionGetHwnd(ZionWindow* w) {return valid(w)?w->host.hwnd():nullptr;}
ZionWebView zionGetWebView(ZionWindow* w) {return valid(w)?static_cast<ZionWebView>(w->host.webView()):nullptr;}
ZionLuaState* zionGetLuaState(ZionWindow* w) {return valid(w)?w->lua.get():nullptr;}
const char* zionGetCacheState(ZionWindow* w) {
    if (!valid(w)) return nullptr;
    using S=ZuiTemplate::CacheStatus;
    return w->cache==S::Hit?"hit":w->cache==S::Written?"written":"memory";
}
int zionShowWindow(ZionWindow* w) {
    if (!valid(w)) return 0;
    w->host.show();
    return 1;
}
int zionPost(ZionWindow* w,const char* event,const char* json) {
    if (!valid(w)) return 0;
    if (!event || !*event || !json || w->host.failed()) {fail("Invalid event or closed document");return 0;}
    try {w->host.push(event,json);return 1;} catch(...) {fail("Cannot queue event");return 0;}
}
int zionClose(ZionWindow* w) {
    return valid(w) && PostMessageW(w->host.hwnd(),WM_CLOSE,0,0);
}
int zionDestroyWindow(ZionWindow* w) {
    if (!valid(w)) return 0;
    if (callbacks || w->creating) {
        // Never free a JS execution context from inside its own native callback.
        w->closing=true;
        return 1;
    }
    release(w);
    return 1;
}
namespace {
int pump(ZionWindow* target) {
    if (!claimThread()) return -1;
    if (running || callbacks || creating) {fail("Nested message loop");return -1;}
    HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if (!stop) {
        if (windows.empty()) uiThread=0;
        fail("Cannot create loop event");return -1;
    }
    running=true;
    AcquireSRWLockExclusive(&loopLock);
    stopEvent=stop;
    ReleaseSRWLockExclusive(&loopLock);
    auto start=GetTickCount64();
    if (target) target->host.show();
    int result=0;
    for (;;) {
        // Reap only between messages. A view can close during a WKE/JS callback.
        bool finished=false;
        for (size_t i=0; i<windows.size();) {
            auto w=windows[i];
            if (!w->closing && !w->host.closed()) {
                const char* problem=nullptr;
                if (w->host.failed()) problem="WKE load failed or navigation blocked";
                else if (!w->pageError.empty()) problem=w->pageError.c_str();
                else if (!w->host.ready() && GetTickCount64()-std::max(start,w->started)>10000)
                    problem="Document ready timeout";
                if (!problem) {++i;continue;}
                fail(problem);
                result=-1;
            }
            if (w==target) finished=true;
            release(w);
        }
        if (finished || result<0) break;
        auto event=MsgWaitForMultipleObjectsEx(1,&stop,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if (event==WAIT_OBJECT_0) break;
        if (event==WAIT_FAILED) {fail("Message wait failed");result=-1;break;}
        MSG msg{};
        if (!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) continue;
        if (msg.message==WM_QUIT) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    AcquireSRWLockExclusive(&loopLock);
    stopEvent=nullptr;
    ReleaseSRWLockExclusive(&loopLock);
    CloseHandle(stop);
    running=false;
    if (windows.empty()) uiThread=0;
    return result;
}
}
int zionRunWindow(ZionWindow* w) {return valid(w)?pump(w):-1;}
int zionRunLoop(void) {return pump(nullptr);}
int zionQuitLoop(void) {
    AcquireSRWLockShared(&loopLock);
    bool ok=stopEvent && SetEvent(stopEvent);
    ReleaseSRWLockShared(&loopLock);
    if (!ok) fail("No active message loop");
    return ok;
}
