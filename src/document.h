#pragma once
#include "wke_host.h"
#include "template.h"

// Owns one template VM and its source snapshot. Native handles belong to the host.
class ZionJSDocument final {
public:
    explicit ZionJSDocument(const std::string& entry, bool preview);
    const ZionJSHostConfig& config() const { return config_; }
    std::string takeHtml() { return std::move(html_); }
    const char* cacheState() const { return renderer_.cacheState(); }
    lua_State* luaState() const { return renderer_.luaState(); }
    std::string themeCss(const std::string& name) const;
    static std::string parseTemplate(const char* input, bool file);

private:
    const std::filesystem::path bin_;
    ZionJSTemplate renderer_;
    ZionJSHostConfig config_;
    std::string html_;
};
