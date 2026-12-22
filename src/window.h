#pragma once
#include "zionjs.h"
#include "wke_host.h"
#include "document.h"

// The C API exposes only a forward declaration. A window is never shared
// between UI threads and cannot be copied or moved after registration.
class ZionJSWindow final {
public:
    explicit ZionJSWindow(const ZionJSWindowOptions& options);
    ~ZionJSWindow();
    ZionJSWindow(const ZionJSWindow&) = delete;
    ZionJSWindow& operator=(const ZionJSWindow&) = delete;

    void create();
    void show();
    void openDevTools();
    bool requestDevReload();
    const std::string& reloadDocument();
    ZionJSWindow* inspectorWindow() const;
    std::string evaluate(const std::string& code) { return host_.evaluate(code); }
    void requestClose();
    void requestDestroy();
    void post(const char* event, const char* json);
    bool closing() const;
    const char* failure(ULONGLONG loopStart) const;
    const char* cacheState() const;
    HWND hwnd() const { return host_.hwnd(); }
    ZionJSWebView webView() const { return static_cast<ZionJSWebView>(host_.webView()); }
    ZionJSLuaState* luaState() const { return document_->luaState(); }

private:
    std::string dispatch(const std::string& method, const std::string& args);
    enum class Phase { Created, Loading, Open, Closing };
    struct Apartment {
        Apartment();
        ~Apartment();
    } apartment_;
    ZionjsOnWebCall const callback_;
    ZionJSOnConsole const console_;
    void* const opaque_;
    Phase phase_ = Phase::Created;
    ULONGLONG started_ = 0;
    std::string pageError_;
    std::shared_ptr<struct ZionJSInspector> inspector_;
    void forwardConsole(const char* source, const char* text);
    std::unique_ptr<ZionJSDocument> document_;
    ZionJSWkeHost host_; // Destroy the WebView before Lua and the apartment.
};
