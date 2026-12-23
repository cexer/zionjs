#include "base/error.h"
#include "../zdevtools/debug_load.h"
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
#include <functional>
#include <fstream>
#include <algorithm>
#include <vector>
extern "C" {
#include "lauxlib.h"
#include "lualib.h"
#include "luajit.h"
}

namespace {
// Only direct children of <zui> have raw bodies. Their end tags are reserved
// delimiters, independent of the embedded language. All other XML goes to pugi.
std::string protectZutBodies(std::string_view text, const std::string& file)
{
    constexpr auto missing = std::string_view::npos;
    constexpr auto space = " \t\r\n";
    std::string result;
    result.reserve(text.size());
    size_t pos = 0, copied = 0, depth = 0;
    auto fail = [&](size_t at, const std::string& message) {
        throw ZionJSError(file + " offset " + std::to_string(at) + ": " + message);
    };
    auto skip = [&](size_t at, std::string_view end) {
        size_t stop = text.find(end, at);
        if (stop == missing) fail(pos, "expected " + std::string(end));
        pos = stop + end.size();
    };
    while ((pos = text.find('<', pos)) != missing) {
        if (text.compare(pos, 4, "<!--") == 0) { skip(pos + 4, "-->"); continue; }
        if (text.compare(pos, 2, "<?") == 0) { skip(pos + 2, "?>"); continue; }
        if (text.compare(pos, 9, "<![CDATA[") == 0) { skip(pos + 9, "]]>"); continue; }
        if (text.compare(pos, 2, "<!") == 0) fail(pos, "unsupported ZUT declaration");

        size_t start = pos++;
        bool closing = pos < text.size() && text[pos] == '/';
        if (closing) ++pos;
        size_t nameEnd = text.find_first_of(" \t\r\n/>", pos);
        if (nameEnd == missing) fail(start, "unterminated tag");
        auto name = text.substr(pos, nameEnd - pos);
        pos = nameEnd;
        while (pos < text.size() && text[pos] != '>') {
            char ch = text[pos++];
            if (ch == '"' || ch == '\'') skip(pos, text.substr(pos - 1, 1));
        }
        if (pos == text.size()) fail(start, "unterminated tag");
        bool empty = text[pos - 1] == '/';
        ++pos;
        if (closing) {
            if (!depth) fail(start, "unexpected closing tag");
            --depth;
            continue;
        }
        if (empty) continue;
        if (depth != 1 || (name != "template" && name != "script")) {
            ++depth;
            continue;
        }

        std::string end = "</" + std::string(name);
        size_t stop = pos;
        for (;;) {
            stop = text.find(end, stop);
            if (stop == missing) fail(start, "expected " + end + ">");
            size_t last = text.find_first_not_of(space, stop + end.size());
            if (last != missing && text[last] == '>') {
                result.append(text.substr(copied, pos - copied));
                result += "<![CDATA[";
                // Split the XML representation, never the text received by Lua.
                auto body = text.substr(pos, stop - pos);
                // A missing end tag must not swallow a sibling declaration.
                if (name == "template") {
                    size_t next = 0;
                    while ((next = body.find("<template", next)) != missing) {
                        next += 9;
                        if (next < body.size() && std::string_view(" \t\r\n/>").find(body[next]) != missing)
                            fail(pos + next - 9, "nested <template> or missing </template>");
                    }
                }
                size_t cut;
                while ((cut = body.find("]]>")) != missing) {
                    result.append(body.substr(0, cut));
                    result += "]]]]><![CDATA[>";
                    body.remove_prefix(cut + 3);
                }
                result.append(body);
                result += "]]>";
                copied = stop;
                pos = last + 1;
                break;
            }
            stop += end.size();
        }
    }
    result.append(text.substr(copied));
    return result;
}

bool parse(pugi::xml_document& doc, const std::string& source, const char* file, std::string& error)
{
    auto result = doc.load_buffer(source.data(), source.size(), pugi::parse_default | pugi::parse_ws_pcdata, pugi::encoding_utf8);
    if (result && !doc.document_element().next_sibling()) return true;
    error = std::string(file) + " offset " + std::to_string(result.offset) + ": " +
        (result ? "multiple roots" : result.description());
    return false;
}

// pugi reports offsets in its internal (wide) buffer, not UTF-8 byte offsets.
struct SourceLines {
    std::vector<size_t> starts{0};
    explicit SourceLines(const std::string& text) {
        auto wide=pugi::as_wide(text);
        for (size_t i=0;i<wide.size();++i) if (wide[i]==L'\n') starts.push_back(i+1);
    }
    int line(pugi::xml_node node) const {
        auto offset=node.offset_debug();
        return offset<0 ? 1 : int(std::upper_bound(starts.begin(),starts.end(),size_t(offset))-starts.begin());
    }
};

void pushNode(lua_State* state, pugi::xml_node node, unsigned depth, const SourceLines* lines=nullptr)
{
    luaL_checkstack(state, 10, "window XML nesting");
    if (depth > 64) luaL_error(state, "window XML nesting exceeds 64");
    lua_newtable(state);
    lua_pushstring(state, pugi::as_utf8(node.name()).c_str());
    lua_setfield(state, -2, "tag");
    if (lines && std::wstring_view(node.name())==L"script") {
        lua_pushinteger(state,lines->line(node.first_child()));
        lua_setfield(state,-2,"sourceLine");
    }
    lua_pushstring(state, pugi::as_utf8(node.child_value()).c_str());
    lua_setfield(state, -2, "text");
    lua_newtable(state);
    for (auto attr : node.attributes()) {
        lua_pushstring(state, pugi::as_utf8(attr.value()).c_str());
        lua_setfield(state, -2, pugi::as_utf8(attr.name()).c_str());
    }
    lua_setfield(state, -2, "attrs");
    lua_newtable(state);
    // Keep the element list for template iteration and the exact order of
    // mixed text/CDATA and elements for children(). Both share node tables.
    lua_newtable(state);
    int elements = 0, parts = 0;
    for (auto child : node.children()) {
        if (child.type() == pugi::node_element) {
            pushNode(state, child, depth + 1, lines);
            lua_pushvalue(state, -1);
            lua_rawseti(state, -4, ++elements);
        } else if (child.type() == pugi::node_pcdata || child.type() == pugi::node_cdata) {
            lua_pushstring(state, pugi::as_utf8(child.value()).c_str());
        } else continue;
        lua_rawseti(state, -2, ++parts);
    }
    lua_setfield(state, -3, "content");
    lua_setfield(state, -2, "children");
}

int arguments(lua_State* state)
{
    auto definitions = static_cast<pugi::xml_document*>(lua_touserdata(state, 1));
    auto layout = static_cast<pugi::xml_document*>(lua_touserdata(state, 2));
    // Collect the entire catalogue before Lua resolves any instance.
    lua_newtable(state); // declarations keyed by name
    lua_newtable(state); // instances in source order
    int instances = 0;
    for (auto item : definitions->document_element().children()) {
        if (std::wstring_view(item.name()) != L"template") {
            pushNode(state, item, 1);
            if (auto file=item.attribute(L"sourceFile")) {
                lua_pushstring(state,pugi::as_utf8(file.value()).c_str());
                lua_setfield(state,-2,"sourceFile");
                lua_pushinteger(state,item.attribute(L"sourceLine").as_int());
                lua_setfield(state,-2,"sourceLine");
                lua_getfield(state,-1,"attrs");
                for (auto key:{"sourceFile","sourceLine"}) { lua_pushnil(state); lua_setfield(state,-2,key); }
                lua_pop(state,1);
            }
            lua_rawseti(state, -2, ++instances);
            continue;
        }
        auto name = pugi::as_utf8(item.attribute(L"name").value());
        lua_getfield(state, -2, name.c_str());
        if (!lua_isnil(state, -1)) return luaL_error(state, "duplicate template: %s", name.c_str());
        lua_pop(state, 1);
        lua_newtable(state);
        std::string source;
        for (auto part : item.children()) source += pugi::as_utf8(part.value());
        lua_pushlstring(state, source.data(), source.size());
        lua_setfield(state, -2, "source");
        if (auto file=item.attribute(L"sourceFile")) {
            lua_pushstring(state,pugi::as_utf8(file.value()).c_str());
            lua_setfield(state,-2,"sourceFile");
            lua_pushinteger(state,item.attribute(L"sourceLine").as_int());
            lua_setfield(state,-2,"sourceLine");
        }
        lua_pushboolean(state, item.attribute(L"override").as_bool());
        lua_setfield(state, -2, "override");
        for (auto key : {L"private", L"framework", L"document"}) {
            lua_pushboolean(state, item.attribute(key).as_bool());
            lua_setfield(state, -2, pugi::as_utf8(key).c_str());
        }
        if (auto children=item.attribute(L"children")) {
            lua_pushstring(state, pugi::as_utf8(children.value()).c_str());
            lua_setfield(state, -2, "children");
        }
        lua_setfield(state, -3, name.c_str());
    }
    pushNode(state, layout->document_element(), 1, static_cast<SourceLines*>(lua_touserdata(state,3)));
    return 3;
}
}

void ZionJSTemplate::loadComponents(const std::filesystem::path& directory,
                                    bool siblingsOnly)
{
    namespace fs = std::filesystem;
    std::string error;
    std::vector<fs::path> paths;
    // A component is a single ZUT or one directory containing its ZUT and assets.
    // Never follow reparse points while enumerating application-provided content.
    auto collect = [&](const fs::directory_entry& entry) {
        if (entry.path().extension()==L".zut" && entry.is_regular_file() &&
            !(GetFileAttributesW(entry.path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT))
            paths.push_back(entry.path());
    };
    const bool framework = components_.empty();
    const std::string prefix=framework ? "zionjs/components/" : siblingsOnly ? "" : "components/";
    std::function<void(const fs::path&)> walk;
    walk = [&](const fs::path& dir) {
        for (const auto& entry : fs::directory_iterator(dir)) {
            if (GetFileAttributesW(entry.path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) continue;
            if (entry.is_directory()) {
                if (!siblingsOnly) walk(entry.path());
            }
            else collect(entry);
        }
    };
    walk(directory);
    std::sort(paths.begin(), paths.end());
    auto catalog = catalog_->document_element();
    for (const auto& path : paths) {
        auto name = path.filename().u8string();
        auto size = fs::file_size(path);
        if (size > 4194304 || components_.size() + size > 4194304) {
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
        auto protectedText=protectZutBodies(source,name);
        if (!parse(doc,protectedText,name.c_str(),error)) throw ZionJSError(error);
        std::unique_ptr<SourceLines> locations;
        auto sourceName=path.lexically_relative(directory).generic_u8string();
        if (debug_) {
            locations=std::make_unique<SourceLines>(protectedText);
            sourceName=prefix+sourceName;
            auto L=state_.get();
            lua_getfield(L,LUA_REGISTRYINDEX,"zion.files");
            lua_pushlstring(L,source.data(),source.size());
            lua_setfield(L,-2,sourceName.c_str());
            lua_pop(L,1);
        }
        auto root = doc.document_element();
        if (std::wstring_view(root.name()) != L"zui" || root.first_attribute())
            throw ZionJSError(name + ": expected <zui> root");
        bool hasFileTemplate = false;
        for (auto item : root.children()) {
            if (item.type() != pugi::node_element) {
                if (std::wstring_view(item.value()).find_first_not_of(L" \r\n\t") != std::wstring_view::npos)
                    throw ZionJSError(name + ": unexpected text under <zui>");
                continue;
            }
            if (std::wstring_view(item.name()) == L"template") {
                auto tag = pugi::as_utf8(item.attribute(L"name").value());
                if (tag.empty()) throw ZionJSError(name + ": missing template name");
                if (name == tag + ".zut") hasFileTemplate = true;
                for (auto attr : item.attributes()) {
                    std::wstring_view key(attr.name());
                    if ((key == L"private" || key == L"override" || key == L"document") &&
                        std::wstring_view(attr.value()) != L"true" && std::wstring_view(attr.value()) != L"false")
                        throw ZionJSError(name + ": expected true or false");
                    if (key != L"name" && key != L"override" && key != L"private" && key != L"children" && key != L"document")
                        throw ZionJSError(name + ": unknown template attribute: " + pugi::as_utf8(attr.name()));
                }
                bool hasText = false;
                for (auto part : item.children()) {
                    if (part.type() == pugi::node_element)
                        throw ZionJSError(name + ": unexpected element in template body");
                    if (std::wstring_view(part.value()).find_first_not_of(L" \r\n\t") != std::wstring_view::npos)
                        hasText = true;
                }
                if (!hasText) throw ZionJSError(name + ": empty template");
                if (debug_) {
                    item.append_attribute(L"sourceFile")=pugi::as_wide(sourceName).c_str();
                    item.append_attribute(L"sourceLine")=locations->line(item.first_child());
                }
                if (framework) item.append_attribute(L"framework") = true;
            }
            // Component src is relative to the declaring file. Normalized output
            // stays inside this components/ tree, including shared sibling modules.
            auto tagName=std::wstring_view(item.name());
            if (tagName==L"style" || tagName==L"script") {
                if (auto src=item.attribute(L"src")) {
                    auto value=pugi::as_utf8(src.value());
                    auto asset=fs::u8path(value);
                    if (asset.empty() || asset.has_root_path() || value.find_first_of(":\\")!=std::string::npos)
                        throw ZionJSError(name + ": invalid component asset path");
                    auto rel=(path.parent_path().lexically_relative(directory)/asset).lexically_normal();
                    if (rel.empty() || *rel.begin()==L"..") throw ZionJSError(name + ": asset outside components");
                    auto resource=prefix+rel.generic_u8string();
                    if (!src.set_value(pugi::as_wide(resource).c_str())) throw ZionJSError("Cannot set component path");
                }
            }
            if (debug_ && tagName==L"script" && !item.attribute(L"src")) {
                item.append_attribute(L"sourceFile")=pugi::as_wide(sourceName).c_str();
                item.append_attribute(L"sourceLine")=locations->line(item.first_child());
            }
            if (!catalog.append_copy(item)) throw ZionJSError("Cannot store ZUT declaration");
        }
        if (!hasFileTemplate) throw ZionJSError(name + ": missing template matching the file name");
        // Fingerprint file boundaries as well as the default instance declarations.
        auto key=path.lexically_relative(directory).generic_u8string();
        components_ += std::to_string(key.size()) + ":" + key + std::to_string(source.size()) + ":" + source;
    }
    ZIONJS_DEBUG("Loaded %zu component templates", paths.size());
}

// A file-backed window may add definitions beside its XML or in a components/
// subdirectory. Never import another folder through a directory junction or
// change other windows' VMs.
void ZionJSTemplate::loadLocalComponents(const std::filesystem::path& windowDirectory)
{
    auto directory = windowDirectory / L"components";
    if (std::filesystem::exists(directory) &&
        (!std::filesystem::is_directory(directory) ||
         (GetFileAttributesW(directory.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)))
        throw ZionJSError("Expected local components directory");
    // Only the dedicated component tree is recursive. Unrelated windows,
    // SDKs and test fixtures can coexist below the application directory.
    loadComponents(windowDirectory,true);
    if (std::filesystem::exists(directory)) loadComponents(directory);
}

ZionJSTemplate::ZionJSTemplate(const std::filesystem::path& directory, bool debug, const ZionJSTemplate* previous)
    : debug_(debug), state_(previous ? previous->state_ : std::shared_ptr<lua_State>(luaL_newstate(),lua_close)), catalog_(std::make_unique<pugi::xml_document>()),
      engine_(ZResources::read(ZResources::moduleDir()/L"zionjs/compiler.lua")) {
    auto state = state_.get();
    if (!state) throw ZionJSError("LuaJIT state allocation failed");
    if (debug_) {
        lua_newtable(state);
        lua_setfield(state,LUA_REGISTRYINDEX,"zion.files");
    }
    catalog_->append_child(L"zui");
    loadComponents(directory/L"components");
    if (previous) return; // The application owns any custom bindings in this VM.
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
    pugi::xml_document tree;
    if (!parse(tree, layout, "window XML", error)) throw ZionJSError(error);
    struct Restore {
        lua_State* L;
        int top;
        ~Restore() { lua_sethook(L,nullptr,0,0); lua_settop(L,top); }
    } restore{state,lua_gettop(state)};
    std::unique_ptr<SourceLines> locations;
    if (debug_) {
        locations=std::make_unique<SourceLines>(layout);
        if (debugLayout_.empty()) {
            debugLayout_=layout;
            // Recompile a fresh instance tree against the original catalogue.
            // No DOM updates or application JS are run during a Lua replay.
            lua_pushlightuserdata(state,this);
            lua_pushcclosure(state,[](lua_State* L)->int {
                auto self=static_cast<ZionJSTemplate*>(lua_touserdata(L,lua_upvalueindex(1)));
                try { self->render(self->debugLayout_); return 0; }
                catch (const std::exception& e) { lua_pushstring(L,e.what()); }
                return lua_error(L);
            },1);
            lua_setfield(state,LUA_REGISTRYINDEX,"zion.replay");
        }
    }
    // A replay installs the line hook together with the same instruction limit.
    auto load=debug_ ? ZionJSLoadScope::current : nullptr;
    if (load && load->line)
        lua_sethook(state,load->line,LUA_MASKLINE|LUA_MASKCOUNT,2000000);
    else if (&layout!=&debugLayout_ || !lua_gethook(state)) lua_sethook(state, [](lua_State* L, lua_Debug*) {
        luaL_error(L, "template instruction budget exceeded");
    }, LUA_MASKCOUNT, 2000000);
    int result = luaL_loadbufferx(state, engine_.data(), engine_.size(), "@compiler.lua", "t");
    if (result == LUA_OK) {
        lua_pushcfunction(state, arguments);
        lua_pushlightuserdata(state, catalog_.get());
        lua_pushlightuserdata(state, &tree);
        lua_pushlightuserdata(state,locations.get());
        result = lua_pcall(state, 3, 3, 0);
    }
    if (result == LUA_OK) {
        if (debug_) {
            lua_newtable(state);
            lua_pushvalue(state,-1);
            lua_setfield(state,LUA_REGISTRYINDEX,"zion.lines");
        }
        result = lua_pcall(state, debug_ ? 4 : 3, 1, 0);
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
    const auto key = fingerprint({"ZionJSTemplate-v9", engine_, components_, layout});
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
