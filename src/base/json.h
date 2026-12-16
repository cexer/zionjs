#pragma once
#include "cJSON.h"
#include <memory>
#include <stdexcept>
#include <string>

// UTF-8 subset of ZTrayIt's ZJsonOwned. cJSON allocations stay inside the DLL.
class ZJsonOwned {
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> value;
public:
    explicit ZJsonOwned(cJSON* data=cJSON_CreateObject()) : value(data,cJSON_Delete) {
        if (!data) throw std::runtime_error("Missing or invalid JSON");
    }
    static ZJsonOwned parse(const std::string& json) {
        return ZJsonOwned(cJSON_ParseWithOpts(json.c_str(),nullptr,1));
    }
    const char* stringValue(const char* name) const {
        auto item=cJSON_GetObjectItemCaseSensitive(value.get(),name);
        return cJSON_IsString(item) ? item->valuestring : nullptr;
    }
    int intValue(const char* name,int fallback) const {
        auto item=cJSON_GetObjectItemCaseSensitive(value.get(),name);
        return cJSON_IsNumber(item) && item->valuedouble == item->valueint ? item->valueint : fallback;
    }
    void setString(const std::string& name,const std::string& text) {
        if (!cJSON_AddStringToObject(value.get(),name.c_str(),text.c_str())) throw std::bad_alloc();
    }
    std::string toString() const {
        std::unique_ptr<char,decltype(&cJSON_free)> bytes(cJSON_PrintUnformatted(value.get()),cJSON_free);
        if (!bytes) throw std::bad_alloc();
        return bytes.get();
    }
};
