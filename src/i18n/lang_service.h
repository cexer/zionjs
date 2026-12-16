#pragma once
#include <functional>
#include <map>
#include <string>

// Derived from ZLangService. Each language is loaded once, then selected in memory.
class ZLangService {
    struct Table {
        std::map<std::string,std::string> entries;
        std::string json;
    };
    std::map<std::string,Table> tables;
    std::string current;
    const Table* find(const char* language) const;
public:
    using Listener=std::function<void(const std::string&)>;
    explicit ZLangService(Listener changed) : notify(std::move(changed)) {}
    void load(const std::string& xml,const std::string& fileStem);
    void setLanguage(const std::string& language);
    const std::string& currentLanguage() const {return current;}
    const std::string* table(const char* language) const;
    const std::string* lookup(const char* key,const char* language) const;
private:
    Listener notify;
};
