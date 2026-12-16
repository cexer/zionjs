#pragma once
#include <string>

namespace ZuiTemplate {
enum class CacheStatus { Memory, Written, Hit };
bool document(const std::wstring& cacheFile, const std::string& engine,
    const std::string& controls, const std::string& layout,
    std::string& html, CacheStatus& status, std::string& error);
bool loadComponents(const std::wstring& directory, std::string& definitions, std::string& error);
bool render(const std::string& engine, const std::string& templates,
            const std::string& layout, std::string& html, std::string& error);
}
