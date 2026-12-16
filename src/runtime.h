#pragma once
#include "window.h"
#include "i18n/lang_service.h"
#include <atomic>
#include <vector>

class ZionJSRuntime final {
public:
    static ZionJSRuntime& instance();
    static void fail(const char* reason, const char* source=__builtin_FILE(), int line=__builtin_LINE());
    static const char* lastError();
    static void quitLoop();
    ZionJSWindow* create(const ZionJSWindowOptions& options);
    ZionJSWindow& window(ZionJSWindow* handle) const;
    void destroy(ZionJSWindow* handle);
    int run(ZionJSWindow* target);
    ZLangService& languages();

private:
    ZionJSRuntime();
    void broadcast(const char* event,const std::string& payload);
    void claimThread();
    void resetThreadIfIdle();
    void release(ZionJSWindow* window);
    std::atomic<DWORD> thread_{0};
    std::vector<std::unique_ptr<ZionJSWindow>> windows_;
    bool running_ = false;
    bool creating_ = false;
    ZLangService languages_;
};
