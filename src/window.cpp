#include "base/error.h"
#include "base/log.h"
#include "base/json.h"
#include "window.h"
#include "i18n/translate.h"
#include <objbase.h>
extern "C" {
#include "lua.h"
}
#include <algorithm>
#include <cstring>

ZionJSWindow::Apartment::Apartment() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        throw ZionJSError("Use an STA thread");
}
ZionJSWindow::Apartment::~Apartment() { CoUninitialize(); }

ZionJSWindow::ZionJSWindow(const ZionJSWindowOptions& options)
    : callback_(options.onWebCall), console_(options.onConsole), opaque_(options.opaque), document_(std::make_unique<ZionJSDocument>(options.entry,options.preview!=0)) {}
ZionJSWindow::~ZionJSWindow() = default;

void ZionJSWindow::create() {
    if (phase_ != Phase::Created) throw ZionJSError("Window already created");
    phase_ = Phase::Loading;
    started_ = GetTickCount64();
    if (document_->debug()) host_.debugTarget=this;
    if (!host_.create(document_->config(), document_->takeHtml(),
                      [this](const auto& method,const auto& args) { return dispatch(method,args); }))
        throw ZionJSError("WKE initialization failed");
}

const std::string& ZionJSWindow::reloadDocument() {
    if (!document_->debug() || closing() || !host_.canReload())
        throw ZionJSError("Target is not ready to reload");
    // Keep the application VM and its bindings. A failed compile must also
    // restore the old debugger's source catalogue and replay closure.
    auto L=luaState();
    int top=lua_gettop(L);
    const char* keys[]={"zion.files","zion.lines","zion.replay"};
    for (auto key:keys) lua_getfield(L,LUA_REGISTRYINDEX,key);
    try {
        auto next=std::make_unique<ZionJSDocument>(document_->debugPath().u8string(),true,document_.get());
        auto html=next->takeHtml();
        host_.prepareReload(html);
        document_.swap(next);
    } catch (...) {
        lua_settop(L,top+3);
        for (int i=2;i>=0;--i) lua_setfield(L,LUA_REGISTRYINDEX,keys[i]);
        throw;
    }
    lua_settop(L,top);
    started_=GetTickCount64();
    pageError_.clear();
    host_.commitReload();
    return document_->debugXml();
}

void ZionJSWindow::show() {
    ZIONJS_DEBUG("Show requested hwnd=%p ready=%d",hwnd(),host_.ready());
    host_.show();
    phase_ = Phase::Open;
}
void ZionJSWindow::requestClose() {
    ZIONJS_DEBUG("Close requested hwnd=%p",hwnd());
    if (!hwnd() || !PostMessageW(hwnd(), WM_CLOSE, 0, 0))
        throw ZionJSError("Cannot request window close");
}
void ZionJSWindow::requestDestroy() { phase_ = Phase::Closing; }
bool ZionJSWindow::closing() const { return phase_ == Phase::Closing || host_.closed(); }
void ZionJSWindow::post(const char* event, const char* json) {
    if (!event || !*event || !json || host_.failed() || closing())
        throw ZionJSError("Invalid event or closed document");
    host_.push(event, json);
    ZIONJS_DEBUG("Queued web event hwnd=%p event=%s bytes=%zu",hwnd(),event,std::strlen(json));
}

std::string ZionJSWindow::dispatch(const std::string& method, const std::string& args) {
    if (closing()) return "{}";
    if (method == "zionjs.console") {
        if (!console_ && !inspector_) return "false";
        auto data = ZJsonOwned::parse(args);
        auto level = data.intValue("level",-1);
        auto source = data.stringValue("source");
        auto message = data.stringValue("message");
        if (level < ZIONJS_LOG_DEBUG || level > ZIONJS_LOG_ERROR || !source || !message ||
            std::strpbrk(source,"\r\n")) return "false";
        if (inspector_) forwardConsole(source,message);
        if (console_) console_(this,level,source,0,message,opaque_);
        return "true";
    }
    if (method == "zionjs.log") return ZionJSLogger::writeWeb(args) ? "true" : "false";
    if (method == "zionjs.error") { pageError_ = args; return "{}"; }
    if (method == "window.readTheme") return document_->themeCss(args);
    std::string result;
    if (ZTranslate::dispatch(method,args,result)) return result;
    ZIONJS_DEBUG("Web call hwnd=%p method=%s bytes=%zu",hwnd(),method.c_str(),args.size());
    const char* reply = callback_ ? callback_(this, method.c_str(), args.c_str(), opaque_) : nullptr;
    if (!reply) ZIONJS_WARNING("Unhandled web call hwnd=%p method=%s",hwnd(),method.c_str());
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
    return document_->cacheState();
}
