#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <functional>
#include <memory>
#include <string>

struct ZionJSHostConfig {
    std::wstring dll, title;
    int width, height, minWidth, minHeight, maxWidth, maxHeight;
    bool resizable, draggable, minimize, maximize, close;
    std::wstring icon;
};
class ZionJSWkeHost {
public:
    using Dispatch = std::function<std::string(const std::string&, const std::string&)>;
    ZionJSWkeHost();
    ~ZionJSWkeHost();
    bool create(const ZionJSHostConfig&, std::string html, Dispatch dispatch);
    HWND hwnd() const;
    void* webView() const;
    class ZionJSWindow* debugTarget = nullptr;
    std::string evaluate(const std::string& code);
    void show();
    bool canReload() const;
    void prepareReload(std::string& html);
    void commitReload();
    void push(const char* name, const std::string& json);
    bool failed() const;
    bool ready() const;
    bool closed() const;
private:
    struct State;
    std::unique_ptr<State> s;
};
