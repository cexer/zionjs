#include "preview.h"
#ifdef ZIONJS_BUILD
#include "window.h"
#endif
#include "wke.h"
#include "cJSON.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <stdexcept>

std::string quote(const std::string& value) {
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> json(cJSON_CreateString(value.c_str()),cJSON_Delete);
    std::unique_ptr<char,decltype(&cJSON_free)> bytes(cJSON_PrintUnformatted(json.get()),cJSON_free);
    if (!bytes) throw std::bad_alloc();
    return bytes.get();
}
std::string readText(const fs::path& file) {
    if (fs::file_size(file)>4194304) throw std::runtime_error("File too large");
    std::ifstream stream(file,std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot read "+file.u8string());
    std::string data((std::istreambuf_iterator<char>(stream)),{});
    if (data.compare(0,3,"\xef\xbb\xbf")==0) data.erase(0,3);
    return data;
}
void Preview::load(const fs::path& entry,const fs::path& mock) {
    file=entry;
    parse(readText(file));
    if (!mock.empty()) replies=readText(mock);
}
void Preview::parse(const std::string& data) {
    const auto text=pugi::as_wide(data);
    auto parsed=xml.load_buffer(text.data(),text.size()*sizeof(wchar_t),pugi::parse_default,pugi::encoding_wchar);
    if (!parsed) throw std::runtime_error(std::string(parsed.description())+" at offset "+std::to_string(parsed.offset));
    if (std::wstring_view(xml.document_element().name())!=L"window") throw std::runtime_error("Expected <window>");
    std::vector<size_t> lines{0};
    for (size_t i=0;i<text.size();++i) if (text[i]=='\n') lines.push_back(i+1);
    tree="[";
    auto visit=[&](auto& self,pugi::xml_node n,int depth)->void {
        if (depth>64) throw std::runtime_error("XML too deep");
        size_t line=std::upper_bound(lines.begin(),lines.end(),static_cast<size_t>(n.offset_debug()))-lines.begin();
        if (!nodes.empty()) tree+=",";
        nodes.push_back(n);
        auto label=pugi::as_utf8(n.name());
        if (auto id=n.attribute(L"id")) label+="#"+pugi::as_utf8(id.value());
        tree+="["+std::to_string(depth)+","+std::to_string(line)+","+quote(label)+"]";
        for (auto child:n.children()) if (child.type()==pugi::node_element) self(self,child,depth+1);
    };
    visit(visit,xml.document_element(),0);
    tree+="]";

}
std::string Preview::source(int index) const {
    if (index<1 || size_t(index)>nodes.size()) return {};
    std::ostringstream stream;
    nodes[index-1].print(stream,L"  ",pugi::format_default,pugi::encoding_utf8);
    auto text=stream.str();
    if (text.size()>16000) {
        text.resize(16000);
        while (!text.empty() && (text.back()&0xc0)==0x80) text.pop_back();
        if (!text.empty() && (text.back()&0x80)) text.pop_back();
        text+="\n…";
    }
    return text;
}
std::string Preview::evaluate(const std::string& code) const {
    if (!hwnd) return {};
#ifdef ZIONJS_BUILD
    return window->evaluate(code);
#else
    auto view=zionjsGetWebView(window);
    if (!view) return {};
    auto result=wkeRunJS(view,code.c_str());
    const char* s=wkeJSToTempString(wkeGlobalExec(view),result);
    return s?s:"";
#endif
}

void Watch::clear() {
    for (auto h:handles) FindCloseChangeNotification(h);
    handles.clear();
}
void Watch::add(const fs::path& folder) {
    auto h=FindFirstChangeNotificationW(folder.c_str(),TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|
        FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_SIZE);
    if (h!=INVALID_HANDLE_VALUE) handles.push_back(h);
}
bool Watch::changed() {
    bool dirty=false;
    for (auto h:handles) if (WaitForSingleObject(h,0)==WAIT_OBJECT_0) {
        FindNextChangeNotification(h);
        dirty=true;
    }
    return dirty;
}
