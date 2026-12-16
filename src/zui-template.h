#pragma once
#include <string>

struct lua_State;
namespace ZuiTemplate {
lua_State* createState();
enum class CacheStatus { Memory, Written, Hit };
bool document(lua_State* state, const std::wstring& cacheFile, const std::string& engine,
    const std::string& controls, const std::string& layout,
    std::string& html, CacheStatus& status, std::string& error);
bool loadComponents(const std::wstring& directory, std::string& definitions, std::string& error);
bool render(lua_State* state, const std::string& engine, const std::string& templates,
            const std::string& layout, std::string& html, std::string& error);
}
