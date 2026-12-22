#include "base/error.h"
#include "base/log.h"
#include "runtime.h"
#include "i18n/translate.h"
#include <algorithm>

namespace {
thread_local char errorText[2048]{};

// One active UI loop per process. Its event may be signalled by another thread.
SRWLOCK loopLock = SRWLOCK_INIT;
HANDLE stopEvent = nullptr;
class LoopEvent {
public:
    LoopEvent() {
        HANDLE h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!h) throw ZionJSError("Cannot create loop event");
        AcquireSRWLockExclusive(&loopLock);
        stopEvent = h;
        ReleaseSRWLockExclusive(&loopLock);
    }
    ~LoopEvent() {
        AcquireSRWLockExclusive(&loopLock);
        CloseHandle(stopEvent);
        stopEvent = nullptr;
        ReleaseSRWLockExclusive(&loopLock);
    }
    bool dispatchOne() const {
        DWORD event = MsgWaitForMultipleObjectsEx(1,&stopEvent,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if (event == WAIT_OBJECT_0) return false;
        if (event == WAIT_FAILED) throw ZionJSError("Message wait failed");
        MSG msg{};
        if (!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) return true;
        if (msg.message == WM_QUIT) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            return false;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        return true;
    }
};
}

ZionJSRuntime& ZionJSRuntime::instance() {
    static ZionJSRuntime app;
    return app;
}
ZionJSRuntime::ZionJSRuntime() : languages_([this](const std::string& language) {
    broadcast("zionjs.language", ZTranslate::languageEvent(language));
}) {}
void ZionJSRuntime::fail(const char* reason, const char* source, int line) {
    if (ZionJSLogger::inCallback()) return;
    strncpy_s(errorText,reason,_TRUNCATE);
    ZionJSLogger::write(ZIONJS_LOG_ERROR, source, line, "%s", reason);
}
const char* ZionJSRuntime::lastError() { return errorText; }

void ZionJSRuntime::claimThread() {
    DWORD expected = 0, tid = GetCurrentThreadId();
    if (!thread_.compare_exchange_strong(expected,tid) && expected != tid)
        throw ZionJSError("Windows must share one STA thread");
}
void ZionJSRuntime::resetThreadIfIdle() {
    if (windows_.empty() && !running_ && !creating_) thread_ = 0;
}
ZLangService& ZionJSRuntime::languages() {
    if (thread_ && thread_ != GetCurrentThreadId()) throw ZionJSError("Use the UI thread");
    return languages_;
}
void ZionJSRuntime::broadcast(const char* event,const std::string& payload) {
    ZIONJS_DEBUG("Broadcast event=%s windows=%zu", event, windows_.size());
    for (auto& w: windows_)
        if (!w->closing()) w->post(event,payload.c_str());
}

ZionJSWindow* ZionJSRuntime::create(const ZionJSWindowOptions& options) {
    if (ZionJSLogger::inCallback()) throw ZionJSError("Cannot create windows in a log callback");
    claimThread();
    if (creating_) throw ZionJSError("Recursive window creation");
    creating_ = true;
    try {
        ZIONJS_INFO("Creating window: %s", options.entry);
        auto item = std::make_unique<ZionJSWindow>(options);
        auto w = item.get();
        windows_.push_back(std::move(item)); // Early JS callbacks can access their own handle.
        try { w->create(); }
        catch (...) { windows_.pop_back(); throw; }
        creating_ = false;
        ZIONJS_INFO("Window created hwnd=%p active=%zu cache=%s",w->hwnd(),windows_.size(),w->cacheState());
        return w;
    } catch (...) {
        creating_ = false;
        resetThreadIfIdle();
        throw;
    }
}
ZionJSWindow& ZionJSRuntime::window(ZionJSWindow* w) const {
    if (thread_ != GetCurrentThreadId() || !w ||
        std::none_of(windows_.begin(),windows_.end(),[w](const auto& p){return p.get()==w;}) ||
        w->closing()) throw ZionJSError("Invalid window or wrong thread");
    return *w;
}
void ZionJSRuntime::release(ZionJSWindow* w) {
    // Inspector callbacks borrow the target's session until the panel is gone.
    if (auto panel=w->inspectorWindow()) release(panel);
    auto it = std::find_if(windows_.begin(),windows_.end(),[w](const auto& p){return p.get()==w;});
    auto owned = std::move(*it);
    windows_.erase(it);
    ZIONJS_INFO("Destroying window hwnd=%p remaining=%zu",owned->hwnd(),windows_.size());
    owned.reset();
    resetThreadIfIdle();
}
void ZionJSRuntime::destroy(ZionJSWindow* w) {
    if (ZionJSLogger::inCallback()) throw ZionJSError("Cannot destroy windows in a log callback");
    window(w).requestDestroy();
    // Never tear down a WKE context inside a callback.
    if (!running_ && !creating_) release(w);
}
int ZionJSRuntime::run(ZionJSWindow* target) {
    if (ZionJSLogger::inCallback()) throw ZionJSError("Cannot start a loop in a log callback");
    if (target) window(target);
    claimThread();
    if (running_ || creating_) throw ZionJSError("Nested message loop");
    running_ = true;
    int result = 0;
    try {
        LoopEvent loop;
        auto start = GetTickCount64();
        ZIONJS_INFO("Message loop started mode=%s windows=%zu",target?"window":"shared",windows_.size());
        if (target) target->show();
        bool finished = false;
        do {
            // An event can close more than one window. Reap all between messages.
            for (size_t i=0; i<windows_.size();) {
                auto w = windows_[i].get();
                if (!w->closing()) {
                    auto problem = w->failure(start);
                    if (!problem) { ++i; continue; }
                    fail(problem);
                    result = -1;
                }
                if (w == target) finished = true;
                release(w);
            }
        } while (!finished && result==0 && loop.dispatchOne());
    } catch (...) {
        running_ = false;
        resetThreadIfIdle();
        throw;
    }
    running_ = false;
    resetThreadIfIdle();
    ZIONJS_INFO("Message loop ended result=%d windows=%zu",result,windows_.size());
    return result;
}
void ZionJSRuntime::quitLoop() {
    AcquireSRWLockShared(&loopLock);
    bool ok = stopEvent && SetEvent(stopEvent);
    ReleaseSRWLockShared(&loopLock);
    if (!ok) throw ZionJSError("No active message loop");
    ZIONJS_DEBUG("Exit requested for active message loop");
}
