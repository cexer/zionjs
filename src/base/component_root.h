#pragma once
#include "error.h"
#include <filesystem>
#include <windows.h>

namespace ZResources {
// Keep a standard component catalogue and its JS/CSS together. A partial
// local installation must not silently borrow assets from a different version.
inline std::filesystem::path standardRoot(const std::filesystem::path& app,
                                          const std::filesystem::path& bin) {
    namespace fs=std::filesystem;
    wchar_t exe[32768];
    auto size=GetModuleFileNameW(nullptr,exe,_countof(exe));
    if (!size || size>=_countof(exe)) throw ZionJSError("Cannot locate host executable");
    for (const auto& root : {app,fs::path(exe).parent_path(),bin}) {
        if (root.empty()) continue;
        auto dir=root/L"zionjs"/L"components";
        if (!fs::exists(dir)) continue;
        if (!fs::is_directory(dir) ||
            (GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) ||
            (GetFileAttributesW(dir.parent_path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT))
            throw ZionJSError("Invalid standard component directory");
        return root;
    }
    throw ZionJSError("Cannot locate zionjs/components");
}
}
