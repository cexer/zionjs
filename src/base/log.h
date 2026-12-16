#pragma once
#include "zionjs.h"
#include <string>

class ZionJSLogger final {
public:
    static bool configure(const ZionJSLogOptions* options) noexcept;
    static bool enabled(int level) noexcept;
    static void write(int level, const char* source, int line, const char* format, ...) noexcept;
    static bool writeWeb(const std::string& json);
    static bool inCallback() noexcept;
};

#define ZIONJS_LOG(level, ...) do { \
    if (ZionJSLogger::enabled(level)) \
        ZionJSLogger::write(level, __FILE__, __LINE__, __VA_ARGS__); \
} while (false)
#define ZIONJS_DEBUG(...) ZIONJS_LOG(ZIONJS_LOG_DEBUG, __VA_ARGS__)
#define ZIONJS_INFO(...)  ZIONJS_LOG(ZIONJS_LOG_INFO, __VA_ARGS__)
#define ZIONJS_WARNING(...) ZIONJS_LOG(ZIONJS_LOG_WARNING, __VA_ARGS__)
#define ZIONJS_ERROR(...) ZIONJS_LOG(ZIONJS_LOG_ERROR, __VA_ARGS__)
