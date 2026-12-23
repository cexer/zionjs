#pragma once
#include "wke_host.h"
#include "template.h"
#include <map>
#include <vector>

// Owns one template VM and its source snapshot. Native handles belong to the host.
class ZionJSDocument final {
public:
    explicit ZionJSDocument(const std::string& entry, bool preview, const ZionJSDocument* previous=nullptr);
    bool debug() const { return debug_; }
    const auto& debugPath() const { return debugPath_; }
    const auto& debugXml() const { return debugXml_; }
    const ZionJSHostConfig& config() const { return config_; }
    std::string takeHtml() { return std::move(html_); }
    const char* cacheState() const { return renderer_.cacheState(); }
    lua_State* luaState() const { return renderer_.luaState(); }
    std::string themeCss(const std::string& name) const;
    static std::string parseTemplate(const char* input, bool file);

private:
    const bool debug_;
    std::filesystem::path debugPath_;
    std::string debugXml_;
    const std::filesystem::path bin_;
    const std::filesystem::path entry_;
    const std::filesystem::path app_;
    const std::filesystem::path standard_;
    const std::filesystem::path& assetRoot(const std::string& name) const;
    std::map<std::string, std::vector<std::string>> themeFiles_;
    std::string inlineAssets(const std::string& html);
    std::string readStyle(const std::string& src) const;
    ZionJSTemplate renderer_;
    ZionJSHostConfig config_;
    std::string html_;
};
