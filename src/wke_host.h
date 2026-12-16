#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <functional>
#include <memory>
#include <string>

struct HostConfig {
    std::wstring dll, title;
    int width, height, minWidth, minHeight, maxWidth, maxHeight;
};
class WkeHost {
public:
    using Dispatch = std::function<std::string(const std::string&, const std::string&)>;
    WkeHost();
    ~WkeHost();
    bool create(const HostConfig&, std::string html, Dispatch dispatch);
    HWND hwnd() const;
    void* webView() const;
    void show();
    void push(const char* name, const std::string& json);
    bool failed() const;
    bool ready() const;
    bool closed() const;
private:
    struct State;
    std::unique_ptr<State> s;
};
