#pragma once
#include <filesystem>
#include <string>

namespace ZResources {
std::filesystem::path moduleDir();
std::filesystem::path localFile(const std::filesystem::path& root,const std::string& name,const char* suffix);
std::string read(const std::filesystem::path& path);
}
