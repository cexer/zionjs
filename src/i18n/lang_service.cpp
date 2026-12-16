#include "lang_service.h"
#include "base/json.h"
#include "pugixml.hpp"
#include <stdexcept>

namespace {
std::string normalize(std::string name) {
    // Treat zh_CN and zh-CN as the same language identifier.
    bool region=false, separator=true;
    for (char& c:name) {
        if (c=='-' || c=='_') {
            if (separator) throw std::runtime_error("Invalid language identifier");
            c='_';
            region=separator=true;
        } else {
            separator=false;
            if (c>='a' && c<='z') { if (region) c-=32; }
            else if (c>='A' && c<='Z') { if (!region) c+=32; }
            else if (c<'0' || c>'9') throw std::runtime_error("Invalid language identifier");
        }
    }
    if (separator) throw std::runtime_error("Invalid language identifier");
    return name;
}

}

void ZLangService::load(const std::string& xml,const std::string& fileStem) {
    pugi::xml_document doc;
    auto result=doc.load_buffer(xml.data(),xml.size(),pugi::parse_default|pugi::parse_ws_pcdata_single,pugi::encoding_utf8);
    if (!result) throw std::runtime_error(std::string("Invalid language XML: ")+result.description());
    auto root=doc.document_element();
    auto list=root.child(L"Strings");
    if (!root || root.next_sibling() || std::wstring(root.name())!=L"Lang" ||
        list.next_sibling(L"Strings")) throw std::runtime_error("Expected Lang/Strings");
    if (!list) list=root; // also accept direct S children as in ZTrayIt
    auto id=root.attribute(L"name");
    auto language=normalize(id?pugi::as_utf8(id.value()):fileStem);
    Table next;
    for (auto node:list.children()) {
        std::string key=pugi::as_utf8(node.attribute(L"key").value());
        if (std::wstring(node.name())!=L"S" || key.empty())
            throw std::runtime_error("Expected S with a nonempty key");
        std::string value;
        for (auto child:node.children()) {
            if (child.type()!=pugi::node_pcdata && child.type()!=pugi::node_cdata)
                throw std::runtime_error("Expected text for "+key);
            value+=pugi::as_utf8(child.value());
        }
        if (!next.entries.emplace(key,value).second) throw std::runtime_error("Duplicate translation: "+key);
    }
    if (next.entries.empty()) throw std::runtime_error("Empty translation table");
    ZJsonOwned json;
    for (const auto& item:next.entries) json.setString(item.first,item.second);
    next.json=json.toString();
    // Publish only after the complete replacement has been parsed and serialized.
    tables.insert_or_assign(language,std::move(next));
    if (language==current) notify(current);
}

void ZLangService::setLanguage(const std::string& language) {
    auto id=normalize(language);
    if (!tables.count(id)) throw std::runtime_error("Language not loaded: "+id);
    if (current==id) return;
    current.swap(id);
    notify(current);
}

const ZLangService::Table* ZLangService::find(const char* language) const {
    auto it=tables.find(language && *language?normalize(language):current);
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
