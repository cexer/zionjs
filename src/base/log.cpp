#include "log.h"
#include "json.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
constexpr int disabled = ZIONJS_LOG_ERROR + 1;
std::atomic<int> threshold{disabled};
SRWLOCK lock = SRWLOCK_INIT;
ZionJSLogOptions settings{};
thread_local bool reporting = false;

const char* filename(const char* path) {
    if (auto p = std::strrchr(path, '\\')) path = p + 1;
    if (auto p = std::strrchr(path, '/')) path = p + 1;
    return path;
}
}

bool ZionJSLogger::configure(const ZionJSLogOptions* options) noexcept {
    if (options && (options->level < ZIONJS_LOG_DEBUG || options->level > ZIONJS_LOG_ERROR))
        return false;
    AcquireSRWLockExclusive(&lock);
    settings = options ? *options : ZionJSLogOptions{};
    threshold.store(settings.callback ? settings.level : disabled);
    ReleaseSRWLockExclusive(&lock);
    return true;
}

bool ZionJSLogger::inCallback() noexcept { return reporting; }

bool ZionJSLogger::enabled(int level) noexcept {
    return !reporting && level >= threshold.load();
}

bool ZionJSLogger::writeWeb(const std::string& json) {
    auto args = ZJsonOwned::parse(json);
    int level = args.intValue("level",-1);
    int line = args.intValue("line",0);
    auto source = args.stringValue("source");
    auto message = args.stringValue("message");
    if (level < ZIONJS_LOG_DEBUG || level > ZIONJS_LOG_ERROR || line < 0 || !message)
        return false;
    if (source && std::strpbrk(source,"\r\n")) return false;
    // Web text (including '%') is data, never a printf format.
    write(level,source && *source ? source : "web",line,"%s",message);
    return true;
}

void ZionJSLogger::write(int level, const char* source, int line, const char* format, ...) noexcept {
    if (!enabled(level)) return;
    // Copy the callback and its context together. Never call host code under a lock.
    AcquireSRWLockShared(&lock);
    const auto sink = settings;
    ReleaseSRWLockShared(&lock);
    if (!sink.callback || level < sink.level) return;

    const auto savedError = GetLastError();
    reporting = true;
    try {
        char local[512];
        va_list args;
        va_start(args, format);
        const int length = std::vsnprintf(local, sizeof(local), format, args);
        va_end(args);
        std::vector<char> expanded;
        const char* message = local;
        if (length < 0) {
            message = "Log formatting failed";
        } else if (static_cast<size_t>(length) >= sizeof(local)) {
            expanded.resize(static_cast<size_t>(length) + 1);
            va_start(args, format);
            std::vsnprintf(expanded.data(), expanded.size(), format, args);
            va_end(args);
            message = expanded.data();
        }
        sink.callback(level, filename(source), line, message, sink.opaque);
    } catch (...) {
        // A diagnostic must not break a framework call or escape the C ABI.
    }
    reporting = false;
    SetLastError(savedError);
}
