#pragma once
#include <stdexcept>
#include <string>

// Preserve the throw site across the DLL's single C exception boundary.
class ZionJSError final : public std::runtime_error {
public:
    explicit ZionJSError(const std::string& text, const char* file = __builtin_FILE(),
                         int number = __builtin_LINE())
        : std::runtime_error(text), source(file), line(number) {}
    const char* const source;
    const int line;
};
