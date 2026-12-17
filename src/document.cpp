#include "base/error.h"
#include "base/log.h"
#include "document.h"
#include "base/resources.h"
#include "pugixml.hpp"
#include <algorithm>
#include <charconv>
#include <fstream>
#include <wincrypt.h>

namespace fs = std::filesystem;
using namespace ZResources;
namespace {
// Only expand ZUT's local script and stylesheet tags. Never scan injected bytes again.
std::string inlineAssets(const fs::path& bin,const fs::path& app,const std::string& html) {
    const std::string js="<script src=\"", css="<link rel=\"stylesheet\" href=\"";
    std::string result;
    size_t pos=0;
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
        if (quote==std::string::npos || html.compare(quote,end.size(),end)!=0)
            throw ZionJSError("Malformed local asset tag");
        auto name=html.substr(begin,quote-begin);
        // zionjs/ is reserved for the runtime. User assets are relative to the XML.
        auto file=localFile(name.rfind("zionjs/",0)==0 ? bin : app,name,script?".js":".css");
        auto bytes=read(file);
        ZIONJS_DEBUG("Inline asset %s bytes=%zu",name.c_str(),bytes.size());
        auto tag=script?"script":"style";
        std::string close=std::string("</")+tag;
        std::string lower=bytes;
        for (char& ch:lower) if (ch>='A' && ch<='Z') ch+='a'-'A';
        if (lower.find(close)!=std::string::npos || result.size()+bytes.size()>16*1024*1024)
            throw ZionJSError("Unsafe inline asset or document too large: "+file.u8string());
        result.append(html,pos,at-pos);
        bool theme=!script && name.rfind("zionjs/themes/",0)==0;
        result+="<"+std::string(tag)+(theme?" id=\"zionjs-theme\"":"")+">\n"+bytes+"\n"+close+">";
        pos=quote+end.size();
    }
}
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
            throw ZionJSError("Invalid zui-window "+pugi::as_utf8(attr)+": expected WxH");
        return n;
    };
    auto sep=text.find_first_of("xX");
    if (sep==std::string::npos)
        throw ZionJSError("Invalid zui-window "+pugi::as_utf8(attr)+": expected WxH");
    return {number(text.data(),text.data()+sep),number(text.data()+sep+1,end)};
}
ZionJSHostConfig windowConfig(const fs::path& bin,pugi::xml_node el) {
    for (auto old:{L"width",L"height",L"min-width",L"min-height",L"max-width",L"max-height"})
        if (el.attribute(old)) throw ZionJSError("Use size/min/max on zui-window");
    auto lo=dimensions(el,L"min",{400,300});
    auto hi=dimensions(el,L"max",{0,0});
    if (hi.width && (hi.width<lo.width || hi.height<lo.height))
        throw ZionJSError("zui-window max is smaller than min");
    auto initial=dimensions(el,L"size",{std::clamp(840,lo.width,hi.width?hi.width:8192),
                                        std::clamp(560,lo.height,hi.height?hi.height:8192)});
    if (initial.width<lo.width || initial.height<lo.height ||
        (hi.width && (initial.width>hi.width || initial.height>hi.height)))
        throw ZionJSError("zui-window size is outside min/max");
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
    return read(localFile(bin_,"zionjs/themes/"+name+".css",".css"));
}

ZionJSDocument::ZionJSDocument(const std::string& entry, bool preview)
    : bin_(moduleDir()), renderer_(bin_/L"zionjs") {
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
        path=localFile(bin_,entry,".xml");
    }
    auto start = GetTickCount64();
    auto xml = read(path);
    pugi::xml_document doc;
    auto parsed = doc.load_buffer(xml.data(),xml.size(),pugi::parse_default,pugi::encoding_utf8);
    if (!parsed) throw ZionJSError(parsed.description());
    auto window = doc.document_element();
    if (!window || (std::wstring(window.name())!=L"window" && std::wstring(window.name())!=L"zui-window") || window.next_sibling())
        throw ZionJSError("Expected one window root");
    config_ = windowConfig(bin_,window);
    renderer_.loadLocalComponents(path.parent_path());
    auto cache = path;
    cache.replace_extension(L".html");
    html_ = inlineAssets(bin_,path.parent_path(),preview ? renderer_.render(xml) : renderer_.renderCached(xml,cache));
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
        if (doc.child(L"window") || doc.child(L"zui-window")) windowConfig(bin,doc.document_element());
    ZionJSTemplate renderer(bin/L"zionjs");
    if (file) renderer.loadLocalComponents(path.parent_path());
    return renderer.render(xml);
}
