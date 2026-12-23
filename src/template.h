#pragma once
#include <filesystem>
#include <memory>
#include <string>

struct lua_State;
namespace pugi { class xml_document; }

// One compiled-source snapshot and one VM per template instance.
// Parsing without a window uses a short-lived instance of the same class.
class ZionJSTemplate final {
public:
    enum class CacheStatus { Memory, Written, Hit };
    explicit ZionJSTemplate(const std::filesystem::path& directory, bool debug=false, const ZionJSTemplate* previous=nullptr);
    ~ZionJSTemplate();
    ZionJSTemplate(const ZionJSTemplate&) = delete;
    ZionJSTemplate& operator=(const ZionJSTemplate&) = delete;

    void loadLocalComponents(const std::filesystem::path& windowDirectory);
    std::string render(const std::string& xml);
    std::string renderCached(const std::string& xml, const std::filesystem::path& cache);
    CacheStatus cacheStatus() const { return status_; }
    const char* cacheState() const;
    lua_State* luaState() const { return state_.get(); }

private:
    const bool debug_;
    void loadComponents(const std::filesystem::path& directory,
                        bool siblingsOnly = false);
    std::shared_ptr<lua_State> state_;
    std::unique_ptr<pugi::xml_document> catalog_;
    std::string engine_, components_;
    std::string debugLayout_;
    CacheStatus status_ = CacheStatus::Memory;
};
