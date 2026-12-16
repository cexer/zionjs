#include "base/error.h"
#include "base/log.h"
#include "lang_service.h"
#include "base/json.h"
#include "pugixml.hpp"

namespace {
std::string normalize(std::string name) {
    // Treat zh_CN and zh-CN as the same language identifier.
    bool region=false, separator=true;
    for (char& c:name) {
        if (c=='-' || c=='_') {
            if (separator) throw ZionJSError("Invalid language identifier");
            c='_';
            region=separator=true;
        } else {
            separator=false;
            if (c>='a' && c<='z') { if (region) c-=32; }
            else if (c>='A' && c<='Z') { if (!region) c+=32; }
            else if (c<'0' || c>'9') throw ZionJSError("Invalid language identifier");
        }
    }
    if (separator) throw ZionJSError("Invalid language identifier");
    return name;
}

}

void ZLangService::load(const std::string& xml,const std::string& fileStem) {
    pugi::xml_document doc;
    auto result=doc.load_buffer(xml.data(),xml.size(),pugi::parse_default|pugi::parse_ws_pcdata_single,pugi::encoding_utf8);
    if (!result) throw ZionJSError(std::string("Invalid language XML: ")+result.description());
    auto root=doc.document_element();
    auto list=root.child(L"Strings");
    if (!root || root.next_sibling() || std::wstring(root.name())!=L"Lang" ||
        list.next_sibling(L"Strings")) throw ZionJSError("Expected Lang/Strings");
    if (!list) list=root; // also accept direct S children as in ZTrayIt
    auto id=root.attribute(L"name");
    auto language=normalize(id?pugi::as_utf8(id.value()):fileStem);
    Table next;
    for (auto node:list.children()) {
        std::string key=pugi::as_utf8(node.attribute(L"key").value());
        if (std::wstring(node.name())!=L"S" || key.empty())
            throw ZionJSError("Expected S with a nonempty key");
        std::string value;
        for (auto child:node.children()) {
            if (child.type()!=pugi::node_pcdata && child.type()!=pugi::node_cdata)
                throw ZionJSError("Expected text for "+key);
            value+=pugi::as_utf8(child.value());
        }
        if (!next.entries.emplace(key,value).second) throw ZionJSError("Duplicate translation: "+key);
    }
    if (next.entries.empty()) throw ZionJSError("Empty translation table");
    ZJsonOwned json;
    for (const auto& item:next.entries) json.setString(item.first,item.second);
    next.json=json.toString();
    // Publish only after the complete replacement has been parsed and serialized.
    tables.insert_or_assign(language,std::move(next));
    ZIONJS_INFO("Translation table loaded lang=%s keys=%zu",language.c_str(),tables.at(language).entries.size());
    if (current.empty() && language=="en_US") current=language;
    if (language==current) notify(current);
}

void ZLangService::setLanguage(const std::string& language) {
    auto id=normalize(language);
    if (!tables.count(id)) {
        if (!tables.count("en_US")) throw ZionJSError("Language not loaded: "+id);
        ZIONJS_WARNING("Language %s unavailable, using en_US",id.c_str());
        id="en_US";
    }
    if (current==id) { ZIONJS_DEBUG("Language already active: %s",id.c_str()); return; }
    current.swap(id);
    ZIONJS_INFO("Language selected: %s",current.c_str());
    notify(current);
}

const ZLangService::Table* ZLangService::find(const char* language) const {
    auto it=tables.find(language && *language?normalize(language):current);
    if (it==tables.end()) it=tables.find("en_US");
    return it==tables.end()?nullptr:&it->second;
}
const std::string* ZLangService::table(const char* language) const {
    auto active=find(language);
    return active?&active->json:nullptr;
}
const std::string* ZLangService::lookup(const char* key,const char* language) const {
    auto active=find(language);
    if (!active) return nullptr;
    auto it=active->entries.find(key);
    return it==active->entries.end()?nullptr:&it->second;
}
