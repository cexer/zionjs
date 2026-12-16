#include "runtime.h"
#include "i18n/translate.h"
#include <algorithm>
#include <stdexcept>

namespace {
thread_local char errorText[2048]{};

// One active UI loop per process. Its event may be signalled by another thread.
SRWLOCK loopLock = SRWLOCK_INIT;
HANDLE stopEvent = nullptr;
class LoopEvent {
public:
    LoopEvent() {
        HANDLE h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!h) throw std::runtime_error("Cannot create loop event");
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
        if (event == WAIT_FAILED) throw std::runtime_error("Message wait failed");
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
void ZionJSRuntime::fail(const char* reason) { strncpy_s(errorText,reason,_TRUNCATE); }
const char* ZionJSRuntime::lastError() { return errorText; }

void ZionJSRuntime::claimThread() {
    DWORD expected = 0, tid = GetCurrentThreadId();
    if (!thread_.compare_exchange_strong(expected,tid) && expected != tid)
        throw std::runtime_error("Windows must share one STA thread");
}
void ZionJSRuntime::resetThreadIfIdle() {
    if (windows_.empty() && !running_ && !creating_) thread_ = 0;
}
ZLangService& ZionJSRuntime::languages() {
    if (thread_ && thread_ != GetCurrentThreadId()) throw std::runtime_error("Use the UI thread");
    return languages_;
}
void ZionJSRuntime::broadcast(const char* event,const std::string& payload) {
    for (auto& w: windows_)
        if (!w->closing()) w->post(event,payload.c_str());
}

ZionJSWindow* ZionJSRuntime::create(const ZionJSWindowOptions& options) {
    claimThread();
    if (creating_) throw std::logic_error("Recursive window creation");
    creating_ = true;
    try {
        auto item = std::make_unique<ZionJSWindow>(options);
        auto w = item.get();
        windows_.push_back(std::move(item)); // Early JS callbacks can access their own handle.
        try { w->create(); }
        catch (...) { windows_.pop_back(); throw; }
        creating_ = false;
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
        w->closing()) throw std::invalid_argument("Invalid window or wrong thread");
    return *w;
}
void ZionJSRuntime::release(ZionJSWindow* w) {
    auto it = std::find_if(windows_.begin(),windows_.end(),[w](const auto& p){return p.get()==w;});
    auto owned = std::move(*it);
    windows_.erase(it);
    owned.reset();
    resetThreadIfIdle();
}
void ZionJSRuntime::destroy(ZionJSWindow* w) {
    window(w).requestDestroy();
    // Never tear down a WKE context inside a callback.
    if (!running_ && !creating_) release(w);
}
int ZionJSRuntime::run(ZionJSWindow* target) {
    if (target) window(target);
    claimThread();
    if (running_ || creating_) throw std::logic_error("Nested message loop");
    running_ = true;
    int result = 0;
    try {
        LoopEvent loop;
        auto start = GetTickCount64();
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
    return result;
}
void ZionJSRuntime::quitLoop() {
    AcquireSRWLockShared(&loopLock);
    bool ok = stopEvent && SetEvent(stopEvent);
    ReleaseSRWLockShared(&loopLock);
    if (!ok) throw std::runtime_error("No active message loop");
}
