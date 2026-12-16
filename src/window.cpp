#include "window.h"
#include "i18n/translate.h"
#include <objbase.h>
#include <algorithm>
#include <stdexcept>

ZionJSWindow::Apartment::Apartment() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        throw std::runtime_error("Use an STA thread");
}
ZionJSWindow::Apartment::~Apartment() { CoUninitialize(); }

ZionJSWindow::ZionJSWindow(const ZionJSWindowOptions& options)
    : callback_(options.onWebCall), opaque_(options.opaque), document_(options.entry) {}
ZionJSWindow::~ZionJSWindow() = default;

void ZionJSWindow::create() {
    if (phase_ != Phase::Created) throw std::logic_error("Window already created");
    phase_ = Phase::Loading;
    started_ = GetTickCount64();
    if (!host_.create(document_.config(), document_.takeHtml(),
                      [this](const auto& method,const auto& args) { return dispatch(method,args); }))
        throw std::runtime_error("WKE initialization failed");
}

void ZionJSWindow::show() {
    host_.show();
    phase_ = Phase::Open;
}
void ZionJSWindow::requestClose() {
    if (!hwnd() || !PostMessageW(hwnd(), WM_CLOSE, 0, 0))
        throw std::runtime_error("Cannot request window close");
}
void ZionJSWindow::requestDestroy() { phase_ = Phase::Closing; }
bool ZionJSWindow::closing() const { return phase_ == Phase::Closing || host_.closed(); }
void ZionJSWindow::post(const char* event, const char* json) {
    if (!event || !*event || !json || host_.failed() || closing())
        throw std::runtime_error("Invalid event or closed document");
    host_.push(event, json);
}

std::string ZionJSWindow::dispatch(const std::string& method, const std::string& args) {
    if (closing()) return "{}";
    if (method == "zionjs.error") { pageError_ = args; return "{}"; }
    if (method == "window.readTheme") return document_.themeCss(args);
    std::string result;
    if (ZTranslate::dispatch(method,args,result)) return result;
    const char* reply = callback_ ? callback_(this, method.c_str(), args.c_str(), opaque_) : nullptr;
    return reply ? reply : "{\"ok\":false,\"error\":\"Unknown command\"}";
}
const char* ZionJSWindow::failure(ULONGLONG loopStart) const {
    if (host_.failed()) return "WKE load failed or navigation blocked";
    if (!pageError_.empty()) return pageError_.c_str();
    if (!host_.ready() && GetTickCount64() - std::max(loopStart,started_) > 10000)
        return "Document ready timeout";
    return nullptr;
}
const char* ZionJSWindow::cacheState() const {
    return document_.cacheState();
}
