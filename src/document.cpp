#include "base/component_root.h"
#include "base/error.h"
#include "base/log.h"
#include "document.h"
#include "zionjs.h"
#include "base/resources.h"
#include "pugixml.hpp"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <wincrypt.h>
extern "C" {
#include "lua.h"
}

static void rememberScript(lua_State* L,const std::string& name,const std::string& bytes) {
    lua_getfield(L,LUA_REGISTRYINDEX,"zion.files");
    lua_pushlstring(L,bytes.data(),bytes.size());
    lua_setfield(L,-2,name.c_str());
    lua_pop(L,1);
}

namespace fs = std::filesystem;
using namespace ZResources;
std::string ZionJSDocument::readStyle(const std::string& src) const {
    auto css=read(localFile(assetRoot(src),src,".css"));
    auto lower=css;
    for (char& ch:lower) if (ch>='A' && ch<='Z') ch+='a'-'A';
    if (lower.find("</style")!=std::string::npos) throw ZionJSError("Unsafe stylesheet: "+src);
    if (css.compare(0,3,"\xEF\xBB\xBF")==0) css.erase(0,3);
    if (debug_) {
        // WKE merges component sheets. An empty end marker keeps the original
        // rule order and still works when a theme is replaced at runtime.
        constexpr char hex[]="0123456789ABCDEF";
        css+="\nhtml[data-z-sheet=\"";
        for (unsigned char b:src) {
            css+='%';
            css+=hex[b>>4];
            css+=hex[b&15];
        }
        css+="\"]{}\n";
    }
    return css;
}

// Only expand ZUT's local script and stylesheet tags. Never scan injected bytes again.
std::string ZionJSDocument::inlineAssets(const std::string& html) {
    const std::string js="<script src=\"", css="<link rel=\"stylesheet\" href=\"";
    std::string result;
    size_t pos=0, componentEnd=std::string::npos;
    for (;;) {
        auto at=std::min(html.find(js,pos),html.find(css,pos));
        // Inline CDATA may contain examples of external resource tags.
        auto raw=std::min(html.find("<script>",pos),html.find("<style>",pos));
        if (raw<at) {
            const std::string end=html.compare(raw,8,"<script>")==0?"</script>":"</style>";
            auto stop=html.find(end,raw);
            if (stop==std::string::npos) throw ZionJSError("Unclosed inline resource");
            stop+=end.size();
            result.append(html,pos,stop-pos);
            pos=stop;
            continue;
        }
        if (at==std::string::npos) return result+html.substr(pos);
        bool script=html.compare(at,js.size(),js)==0;
        auto begin=at+(script?js:css).size();
        auto quote=html.find('"',begin);
        std::string end=script?"\"></script>":"\">";
        if (quote==std::string::npos) throw ZionJSError("Malformed local asset tag");
        auto name=html.substr(begin,quote-begin);
        result.append(html,pos,at-pos);
        // The template slot precedes the theme link. Keep only explicit paths
        // for this document. Inactive theme files are not opened until selected.
        const std::string condition="\" theme=\"";
        if (!script && html.compare(quote,condition.size(),condition)==0) {
            auto first=quote+condition.size(), last=html.find("\">",first);
            if (last==std::string::npos) throw ZionJSError("Malformed component theme");
            auto key=html.substr(first,last-first);
            if (key.empty() || key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
                throw ZionJSError("Invalid component theme");
            themeFiles_[key].push_back(name);
            pos=last+2;
            continue;
        }
        if (html.compare(quote,end.size(),end)!=0) throw ZionJSError("Malformed local asset tag");
        const std::string prefix="zionjs/themes/";
        bool theme=!script && name.rfind(prefix,0)==0;
        std::string bytes;
        if (script) {
            bytes=read(localFile(assetRoot(name),name,".js"));
            if (debug_) {
                rememberScript(renderer_.luaState(),name,bytes);
                bytes="/*@zion:1:"+name+"*/"+bytes;
                if (name=="zionjs/ui.js") {
                    auto probe=read(localFile(bin_,"zionjs/devtools.js",".js"));
                    rememberScript(renderer_.luaState(),"zionjs/devtools.js",probe);
                    bytes+="\n;/*@zion:1:zionjs/devtools.js*/"+probe;
                }
            }
            auto lower=bytes;
            for (char& ch:lower) if (ch>='A' && ch<='Z') ch+='a'-'A';
            if (lower.find("</script")!=std::string::npos) throw ZionJSError("Unsafe script: "+name);
        } else if (theme) {
            if (name.size()<=prefix.size()+4 || name.substr(name.size()-4)!=".css")
                throw ZionJSError("Invalid theme link");
            bytes=themeCss(name.substr(prefix.size(),name.size()-prefix.size()-4));
        } else bytes=readStyle(name);
        if (result.size()+bytes.size()>16*1024*1024) throw ZionJSError("Document too large");
        ZIONJS_DEBUG("Inline asset %s bytes=%zu",name.c_str(),bytes.size());
        if (script) {
            result+="<script>\n"+bytes+"\n</script>";
        } else if (theme) {
            result+="<style id=\"zionjs-theme\">\n"+bytes+"\n</style>";
        } else {
            // WKE can change font fallback with many small style elements.
            // Coalesce adjacent component sheets only, preserving cascade order.
            bool component=name.rfind("zionjs/components/",0)==0 || name.rfind("components/",0)==0;
            if (component && componentEnd==result.size()) result.resize(result.size()-8);
            else result+="<style>";
            result+="\n"+bytes+"\n</style>";
            componentEnd=component ? result.size() : std::string::npos;
        }
        pos=quote+end.size();
    }
}
namespace {
struct Extent { int width, height; };
Extent dimensions(pugi::xml_node el,const wchar_t* attr,Extent fallback) {
    auto value=el.attribute(attr);
    if (!value) return fallback;
    const std::string text=pugi::as_utf8(value.value());
    const auto end=text.data()+text.size();
    auto number=[&](const char* first,const char* last) {
        int n=0;
        auto result=std::from_chars(first,last,n);
        if (result.ec!=std::errc{} || result.ptr!=last || n<1 || n>8192)
            throw ZionJSError("Invalid window "+pugi::as_utf8(attr)+": expected WxH");
        return n;
    };
    auto sep=text.find_first_of("xX");
    if (sep==std::string::npos)
        throw ZionJSError("Invalid window "+pugi::as_utf8(attr)+": expected WxH");
    return {number(text.data(),text.data()+sep),number(text.data()+sep+1,end)};
}
ZionJSHostConfig windowConfig(const fs::path& bin,pugi::xml_node el) {
    for (auto old:{L"width",L"height",L"min-width",L"min-height",L"max-width",L"max-height"})
        if (el.attribute(old)) throw ZionJSError("Use size/min/max on window");
    auto lo=dimensions(el,L"min",{400,300});
    auto hi=dimensions(el,L"max",{0,0});
    if (hi.width && (hi.width<lo.width || hi.height<lo.height))
        throw ZionJSError("window max is smaller than min");
    auto initial=dimensions(el,L"size",{std::clamp(840,lo.width,hi.width?hi.width:8192),
                                        std::clamp(560,lo.height,hi.height?hi.height:8192)});
    if (initial.width<lo.width || initial.height<lo.height ||
        (hi.width && (initial.width>hi.width || initial.height>hi.height)))
        throw ZionJSError("window size is outside min/max");
    auto flag = [&](const wchar_t* key) {
        std::wstring v = el.attribute(key).as_string(L"true");
        if (v==L"true" || v==L"1") return true;
        if (v==L"false" || v==L"0") return false;
        throw ZionJSError("Expected true or false for "+pugi::as_utf8(key));
    };
    const std::string buttons=pugi::as_utf8(el.attribute(L"buttons").value());
    bool minimize=false, maximize=false, close=false;
    if (!buttons.empty()) {
        size_t start=0;
        for (;;) {
            auto end=buttons.find('|',start);
            auto key=buttons.substr(start,end-start);
            bool* value=key=="min"?&minimize:key=="max"?&maximize:key=="close"?&close:nullptr;
            if (!value || *value) throw ZionJSError("Invalid or duplicate window button: "+key);
            *value=true;
            if (end==std::string::npos) break;
            start=end+1;
        }
    }
    return {(bin/L"wke.dll").wstring(),el.attribute(L"title").as_string(L"ZionJS"),
            initial.width,initial.height,lo.width,lo.height,hi.width,hi.height,
            flag(L"resizable"),flag(L"draggable"),minimize,maximize,close,{}};
}

// WKE receives an in-memory document. Resolve the icon relative to its XML
// at load time so replacing an image does not invalidate the template cache.
void loadIcon(ZionJSHostConfig& config, const fs::path& folder, const std::string& name, std::string& html) {
    if (name.empty()) return;
    const bool png=fs::u8path(name).extension()==L".png";
    auto path=localFile(folder,name,png?".png":".ico");
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    auto length=in.tellg();
    if (length<=0 || length>1024*1024) throw ZionJSError("Missing or oversized window icon");
    config.icon=path.wstring();
    auto at=html.find("id=\"brand\"");
    if (at==std::string::npos) return;
    std::string data(static_cast<size_t>(length),0);
    if (!in.seekg(0).read(data.data(),data.size())) throw ZionJSError("Cannot read window icon");
    DWORD size=0;
    const DWORD format=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
    auto encode=[&](char* buf) {
        if (!CryptBinaryToStringA(reinterpret_cast<const BYTE*>(data.data()),static_cast<DWORD>(data.size()),
                                  format,buf,&size)) throw ZionJSError("Cannot encode window icon");
    };
    encode(nullptr);
    std::string encoded(size,0);
    encode(encoded.data());
    html.insert(at,std::string("src=\"data:image/")+(png?"png":"x-icon")+";base64,"+encoded.c_str()+"\" ");
}
}

std::string ZionJSDocument::themeCss(const std::string& name) const {
    if (name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos)
        throw ZionJSError("Invalid theme name");
    std::string css=readStyle("zionjs/themes/"+name+".css");
    auto matches=themeFiles_.find(name);
    if (matches!=themeFiles_.end()) {
        for (const auto& file:matches->second) {
            css+="\n";
            css+=readStyle(file);
            if (css.size()>4*1024*1024) throw ZionJSError("Theme too large");
        }
    }
    return css;
}

const fs::path& ZionJSDocument::assetRoot(const std::string& name) const {
    if (name.rfind("zionjs/components/",0)==0) return standard_;
    return name.rfind("zionjs/",0)==0 ? bin_ : app_;
}

static fs::path documentPath(const fs::path& bin, const std::string& entry, bool preview) {
    fs::path path;
    if (preview) {
        auto input=fs::u8path(entry);
        auto drive=input.root_name().native();
        auto ext=input.extension().native();
        if (!input.is_absolute() || drive.size()!=2 || drive[1]!=L':' ||
            _wcsicmp(ext.c_str(),L".xml") || input.relative_path().native().find(L':')!=std::wstring::npos ||
            GetDriveTypeW(input.root_path().c_str())==DRIVE_REMOTE)
            throw ZionJSError("Expected a local .xml preview");
        path=localFile(input.root_path(),input.relative_path().u8string(),input.extension().u8string().c_str());
    } else {
        path=localFile(bin,entry,".xml");
    }
    return path;
}

ZionJSDocument::ZionJSDocument(const std::string& entry, bool preview, const ZionJSDocument* previous)
    : debug_(previous ? previous->debug() : zionjsIsDevToolsEnabled()!=0), bin_(moduleDir()),
      entry_(documentPath(bin_,entry,preview)), app_(entry_.parent_path()),
      standard_(standardRoot(app_,bin_)),
      renderer_(standard_/L"zionjs",debug_,previous ? &previous->renderer_ : nullptr) {
    const auto& path=entry_;
    auto start = GetTickCount64();
    auto xml = read(path);
    pugi::xml_document doc;
    auto parsed = doc.load_buffer(xml.data(),xml.size(),pugi::parse_default,pugi::encoding_utf8);
    if (!parsed) throw ZionJSError(parsed.description());
    auto window = doc.document_element();
    if (!window || std::wstring(window.name())!=L"window" || window.next_sibling())
        throw ZionJSError("Expected one window root");
    config_ = windowConfig(bin_,window);
    renderer_.loadLocalComponents(path.parent_path());
    auto cache = path;
    cache.replace_extension(L".html");
    html_ = inlineAssets((preview || debug_) ? renderer_.render(xml) : renderer_.renderCached(xml,cache));
    if (debug_) { rememberScript(renderer_.luaState(),"$xml",xml); debugPath_=path; debugXml_=std::move(xml); }
    loadIcon(config_,path.parent_path(),pugi::as_utf8(window.attribute(L"icon").value()),html_);
    ZIONJS_DEBUG("Document %s size=%dx%d bytes=%zu elapsed=%llums",entry.c_str(),
                 config_.width,config_.height,html_.size(),GetTickCount64()-start);
}

std::string ZionJSDocument::parseTemplate(const char* input, bool file) {
    if (!input || !*input) throw ZionJSError("Empty template");
    auto bin = moduleDir();
    auto path = file ? localFile(bin,input,".xml") : fs::path();
    auto xml = file ? read(path) : std::string(input);
    pugi::xml_document doc;
    if (doc.load_buffer(xml.data(),xml.size(),pugi::parse_default,pugi::encoding_utf8))
        if (doc.child(L"window")) windowConfig(bin,doc.document_element());
    ZionJSTemplate renderer(standardRoot(path.parent_path(),bin)/L"zionjs");
    if (file) renderer.loadLocalComponents(path.parent_path());
    return renderer.render(xml);
}
