#include "resources.h"
#include "zionjs.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <fstream>
#include <stdexcept>
namespace fs=std::filesystem;
namespace ZResources {
fs::path moduleDir() {
    HMODULE dll{};
    wchar_t buf[32768];
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&zionjsCreateWindow), &dll))
        throw std::runtime_error("Cannot locate zionjs.dll");
    auto len=GetModuleFileNameW(dll,buf,_countof(buf));
    if (!len || len>=_countof(buf)) throw std::runtime_error("Invalid module path");
    return fs::path(buf).parent_path();
}
std::string read(const fs::path& path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    auto len=f.tellg();
    if (len<=0 || len>4*1024*1024) throw std::runtime_error("Missing or invalid resource: "+path.u8string());
    std::string text(static_cast<size_t>(len),'\0');
    if (!f.seekg(0).read(text.data(),text.size()) || text.find('\0')!=std::string::npos ||
        !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),nullptr,0))
        throw std::runtime_error("Cannot read UTF-8: "+path.u8string());
    return text;
}
fs::path localFile(const fs::path& root,const std::string& name,const char* suffix) {
    auto rel=fs::u8path(name);
    if (rel.has_root_path() || name.find(':')!=std::string::npos || rel.extension()!=suffix)
        throw std::runtime_error("Expected a relative local path: "+name);
    auto path=root;
    for (const auto& part:rel) {
        path/=part;
        if (part==".." || part=="." || part.empty() || fs::is_symlink(path))
            throw std::runtime_error("Invalid resource path: "+name);
    }
    auto resolved=fs::weakly_canonical(path).lexically_relative(fs::canonical(root));
    if (resolved.empty() || *resolved.begin()=="..") throw std::runtime_error("Resource outside its directory");
    return path;
}
}
