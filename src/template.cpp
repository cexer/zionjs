#include "base/error.h"
#include "base/log.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <string_view>
#pragma comment(lib, "advapi32.lib")
#include "template.h"
#include "base/resources.h"
#include "pugixml.hpp"
#include <memory>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <vector>
extern "C" {
#include "lauxlib.h"
#include "lualib.h"
#include "luajit.h"
}

namespace {
bool parse(pugi::xml_document& doc, const std::string& source, const char* file, std::string& error)
{
    auto result = doc.load_buffer(source.data(), source.size(), pugi::parse_default, pugi::encoding_utf8);
    if (result && !doc.document_element().next_sibling()) return true;
    error = std::string(file) + " offset " + std::to_string(result.offset) + ": " +
        (result ? "multiple roots" : result.description());
    return false;
}

void pushNode(lua_State* state, pugi::xml_node node, unsigned depth)
{
    luaL_checkstack(state, 10, "window XML nesting");
    if (depth > 64) luaL_error(state, "window XML nesting exceeds 64");
    lua_newtable(state);
    lua_pushstring(state, pugi::as_utf8(node.name()).c_str());
    lua_setfield(state, -2, "tag");
    lua_pushstring(state, pugi::as_utf8(node.child_value()).c_str());
    lua_setfield(state, -2, "text");
    lua_newtable(state);
    for (auto attr : node.attributes()) {
        lua_pushstring(state, pugi::as_utf8(attr.value()).c_str());
        lua_setfield(state, -2, pugi::as_utf8(attr.name()).c_str());
    }
    lua_setfield(state, -2, "attrs");
    lua_newtable(state);
    int i = 0;
    for (auto child : node.children()) {
        if (child.type() != pugi::node_element) continue;
        pushNode(state, child, depth + 1);
        lua_rawseti(state, -2, ++i);
    }
    lua_setfield(state, -2, "children");
}

int arguments(lua_State* state)
{
    auto definitions = static_cast<pugi::xml_document*>(lua_touserdata(state, 1));
    auto layout = static_cast<pugi::xml_document*>(lua_touserdata(state, 2));
    auto root = definitions->document_element();
    if (std::wstring(root.name()) != L"zui-components") return luaL_error(state, "expected zui-components");
    lua_newtable(state);
    for (auto def : root.children()) {
        if (def.type() != pugi::node_element) continue;
        auto body = def.child(L"template");
        if (!body || !*body.child_value()) return luaL_error(state, "missing or empty Template");
        lua_getfield(state, -1, pugi::as_utf8(def.name()).c_str());
        if (!lua_isnil(state, -1)) return luaL_error(state, "duplicate template");
        lua_pop(state, 1);
        lua_pushstring(state, pugi::as_utf8(body.child_value()).c_str());
        lua_setfield(state, -2, pugi::as_utf8(def.name()).c_str());
    }
    pushNode(state, layout->document_element(), 1);
    return 2;
}
}

void ZionJSTemplate::loadComponents(const std::filesystem::path& directory)
{
    namespace fs = std::filesystem;
    std::string error;
    std::vector<fs::path> paths;
    for (const auto& entry : fs::directory_iterator(directory)) {
        const auto& path = entry.path();
        if (path.extension() == L".zut" && path.filename().wstring().find(L"zui-") == 0
            && !entry.is_symlink() && entry.is_regular_file()) paths.push_back(path);
    }
    std::sort(paths.begin(), paths.end());
    std::string result = "<zui-components>";
    for (const auto& path : paths) {
        auto name = path.filename().u8string();
        auto size = fs::file_size(path);
        if (size > 4194304 || result.size() + size > 4194304) {
            error = name + ": template limit exceeded";
            throw ZionJSError(error);
        }
        std::string source(static_cast<size_t>(size), '\0');
        std::ifstream file(path, std::ios::binary);
        if (!file.read(source.data(), source.size())) {
            error = name + ": could not read component";
            throw ZionJSError(error);
        }
        pugi::xml_document doc;
        if (!parse(doc, source, name.c_str(), error)) throw ZionJSError(error);
        auto tag = pugi::as_utf8(doc.document_element().name());
        if (tag.compare(0, 4, "zui-") != 0 || !doc.document_element().child(L"template")) {
            error = name + ": expected zui-* with template";
            throw ZionJSError(error);
        }
        if (name != tag + ".zut") {
            error = name + ": component name mismatch";
            throw ZionJSError(error);
        }
        if (source.compare(0, 3, "\xef\xbb\xbf") == 0) source.erase(0,3);
        result += source;
    }
    components_ = result + "</zui-components>";
    ZIONJS_DEBUG("Loaded %zu component templates", paths.size());
}

ZionJSTemplate::ZionJSTemplate(const std::filesystem::path& directory)
    : state_(luaL_newstate(),lua_close), engine_(ZResources::read(directory/L"zui-template.lua")) {
    auto state = state_.get();
    if (!state) throw ZionJSError("LuaJIT state allocation failed");
    loadComponents(directory/L"zui-components");
    for (lua_CFunction open : {luaopen_base, luaopen_string, luaopen_table, luaopen_jit}) {
        lua_pushcfunction(state, open);
        if (lua_pcall(state, 0, 0, 0) != 0) throw ZionJSError("LuaJIT initialization failed");
    }
}
ZionJSTemplate::~ZionJSTemplate() = default;

const char* ZionJSTemplate::cacheState() const {
    return status_ == CacheStatus::Hit ? "hit" : status_ == CacheStatus::Written ? "written" : "memory";
}

std::string ZionJSTemplate::render(const std::string& layout)
{
    status_ = CacheStatus::Memory;
    ZIONJS_DEBUG("Template render started xmlBytes=%zu",layout.size());
    auto state = state_.get();
    std::string error;
    pugi::xml_document definitions, tree;
    if (!parse(definitions, components_, "zui-components", error) ||
        !parse(tree, layout, "window XML", error)) throw ZionJSError(error);
    struct Restore {
        lua_State* L;
        int top;
        ~Restore() { lua_sethook(L,nullptr,0,0); lua_settop(L,top); }
    } restore{state,lua_gettop(state)};
    lua_sethook(state, [](lua_State* L, lua_Debug*) {
        luaL_error(L, "template instruction budget exceeded");
    }, LUA_MASKCOUNT, 2000000);
    int result = luaL_loadbufferx(state, engine_.data(), engine_.size(), "@zui-template.lua", "t");
    if (result == LUA_OK) {
        lua_pushcfunction(state, arguments);
        lua_pushlightuserdata(state, &definitions);
        lua_pushlightuserdata(state, &tree);
        result = lua_pcall(state, 2, 2, 0);
    }
    if (result == LUA_OK) {
        result = lua_pcall(state, 2, 1, 0);
    }
    if (result != LUA_OK || lua_type(state, -1) != LUA_TSTRING) {
        const char* detail = lua_tostring(state, -1);
        throw ZionJSError(detail ? detail : "expected HTML");
    }
    size_t size = 0;
    const char* bytes = lua_tolstring(state, -1, &size);
    if (!size) throw ZionJSError("Empty template output");
    ZIONJS_DEBUG("Template render complete htmlBytes=%zu",size);
    return std::string(bytes, size);
}
namespace {
// One digest binds the complete source snapshot to the resulting document.
// This detects stale or damaged files, not malicious edits to local UI code.
std::string fingerprint(std::initializer_list<std::string_view> parts)
{
    HCRYPTPROV provider = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
        return {};
    HCRYPTHASH hash = 0;
    std::string result;
    if (CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash)) {
        bool ok = true;
        for (auto part : parts) {
            DWORD length = static_cast<DWORD>(part.size());
            if (!CryptHashData(hash, reinterpret_cast<const BYTE*>(&length), sizeof(length), 0) ||
                !CryptHashData(hash, reinterpret_cast<const BYTE*>(part.data()), length, 0)) {
                ok = false;
                break;
            }
        }
        BYTE digest[32];
        DWORD size = sizeof(digest);
        if (ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &size, 0)) {
            const char hex[] = "0123456789abcdef";
            for (BYTE byte : digest) {
                result.push_back(hex[byte >> 4]);
                result.push_back(hex[byte & 15]);
            }
        }
        CryptDestroyHash(hash);
    }
    CryptReleaseContext(provider, 0);
    return result;
}

bool publish(const std::wstring& path, const std::string& bytes)
{
    auto tmp = path + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
        std::to_wstring(GetTickCount64()) + L".tmp";
    HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD count = 0;
    bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr)
        && count == bytes.size() && FlushFileBuffers(file);
    if (!CloseHandle(file)) ok = false;
    if (ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
}
}

std::string ZionJSTemplate::renderCached(const std::string& layout, const std::filesystem::path& cacheFile)
{
    // Cache the generated HTML before JS/CSS inlining and per-host bridge injection.
    auto path = cacheFile.wstring();
    const auto key = fingerprint({"ZionJSTemplate-v6", engine_, components_, layout});
    const std::string prefix = "\n<!-- ZionJSTemplate sha256=";
    auto footer = [&](std::string_view page) {
        auto digest = fingerprint({key, page});
        return digest.empty() ? std::string() : prefix + digest + " -->\n";
    };
    status_ = CacheStatus::Memory;
    if (!key.empty()) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        auto len = file.tellg();
        if (len > 0 && len <= 9 * 1024 * 1024) {
            std::string bytes(static_cast<size_t>(len), '\0');
            if (file.seekg(0).read(bytes.data(), bytes.size())) {
                auto end = bytes.rfind(prefix);
                if (end != std::string::npos && end > 0 &&
                    bytes.substr(end) == footer(std::string_view(bytes.data(), end))) {
                    status_ = CacheStatus::Hit;
                    ZIONJS_DEBUG("HTML cache hit bytes=%zu",end);
                    return bytes.substr(0,end);
                }
            }
        }
        if (len >= 0) ZIONJS_WARNING("HTML cache stale or damaged, regenerating");
        else ZIONJS_DEBUG("HTML cache miss");
    }
    auto html = render(layout);
    auto stamp = footer(html);
    if (!key.empty() && !stamp.empty() && publish(path, html + stamp)) status_ = CacheStatus::Written;
    if (status_ == CacheStatus::Memory) ZIONJS_WARNING("HTML not cached; using in-memory document");
    else ZIONJS_DEBUG("HTML cache written bytes=%zu",html.size());
    return html;
}
