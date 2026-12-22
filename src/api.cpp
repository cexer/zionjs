#include "base/error.h"
#include "../zdevtools/debug_load.h"
#include "zionjs.h"
#include "runtime.h"
#include "base/log.h"
#include "document.h"
#include <cstring>
#include <windows.h>
#include "base/resources.h"

namespace {
bool devToolsEnabled = false;
// Single exception boundary for the C ABI. No C++ exceptions cross the DLL.
template<class T, class Action>
T invoke(T failure, Action action) noexcept {
    try { return action(); }
    catch (const ZionJSError& e) { ZionJSRuntime::fail(e.what(),e.source,e.line); }
    catch (const std::exception& e) { ZionJSRuntime::fail(e.what()); }
    catch (...) { ZionJSRuntime::fail("Unexpected ZionJS failure"); }
    return failure;
}
template<class Action>
int execute(Action action) noexcept {
    return invoke(0,[&]{ action(); return 1; });
}
ZionJSRuntime& runtime() { return ZionJSRuntime::instance(); }
const char* parseOnly(const char* input, bool file) {
    return invoke<const char*>(nullptr,[&] {
        thread_local std::string parsed;
        parsed = ZionJSDocument::parseTemplate(input,file);
        return parsed.c_str();
    });
}
}

int zionjsSetLogOptions(ZionJSLogOptions* options) {
    if (ZionJSLogger::configure(options)) return 1;
    ZionJSRuntime::fail("Invalid log level");
    return 0;
}

const char* zionjsGetOSLanguage(void) {
    thread_local char name[LOCALE_NAME_MAX_LENGTH];
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    const auto id = MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT);
    if (!LCIDToLocaleName(id,locale,LOCALE_NAME_MAX_LENGTH,0) || !*locale ||
        !WideCharToMultiByte(CP_UTF8,0,locale,-1,name,sizeof(name),nullptr,nullptr))
        return "en_US";
    for (char* p = name; *p; ++p) if (*p == '-') *p = '_';
    return name;
}

void zionjsEnableDevTools(int enabled) { devToolsEnabled = enabled != 0; }
int zionjsOpenDevTools(ZionJSWindow* w) {
    return execute([&]{ runtime().window(w).openDevTools(); });
}
int zionjsIsDevToolsEnabled(void) { return devToolsEnabled; }

uint32_t zionjsGetVersion(void) { return ZIONJS_ABI_VERSION; }
const char* zionjsGetLastError(void) { return ZionJSRuntime::lastError(); }

void* zionjsAlloc(size_t bytes) {
    if (!bytes || bytes > PTRDIFF_MAX) {
        ZionJSRuntime::fail("Invalid allocation size");
        return nullptr;
    }
    void* memory = HeapAlloc(GetProcessHeap(),0,bytes);
    if (!memory) ZionJSRuntime::fail("Memory allocation failed");
    return memory;
}
void zionjsFree(void* memory) {
    if (memory && !HeapFree(GetProcessHeap(),0,memory)) ZionJSRuntime::fail("Memory release failed");
}

const char* zionjsParseTemplate(const char* xml) { return parseOnly(xml,false); }
const char* zionjsParseTemplateFile(const char* entry) { return parseOnly(entry,true); }
ZionJSWindow* zionjsCreateWindow(const ZionJSWindowOptions* opt) {
    return invoke<ZionJSWindow*>(nullptr,[&] {
        const bool inspecting=opt && opt->size==sizeof(ZionJSPreviewOptions) && opt->preview==1 && devToolsEnabled;
        if (!opt || (!inspecting && opt->size != sizeof(*opt)) || !opt->entry)
            throw ZionJSError("Invalid ZionJSWindowOptions");
        if (opt->preview!=0 && opt->preview!=1) throw ZionJSError("Invalid preview flag");
        ZionJSLoadScope scope(inspecting ? &reinterpret_cast<const ZionJSPreviewOptions*>(opt)->load : nullptr);
        return runtime().create(*opt);
    });
}
void* zionjsGetHwnd(ZionJSWindow* w) {
    return invoke<void*>(nullptr,[&]{ return runtime().window(w).hwnd(); });
}
ZionJSWebView zionjsGetWebView(ZionJSWindow* w) {
    return invoke<ZionJSWebView>(nullptr,[&]{ return runtime().window(w).webView(); });
}
ZionJSLuaState* zionjsGetLuaState(ZionJSWindow* w) {
    return invoke<ZionJSLuaState*>(nullptr,[&]{ return runtime().window(w).luaState(); });
}
const char* zionjsGetCacheState(ZionJSWindow* w) {
    return invoke<const char*>(nullptr,[&]{ return runtime().window(w).cacheState(); });
}
int zionjsShowWindow(ZionJSWindow* w) { return execute([&]{ runtime().window(w).show(); }); }
int zionjsCloseWindow(ZionJSWindow* w) { return execute([&]{ runtime().window(w).requestClose(); }); }
int zionjsDestroyWindow(ZionJSWindow* w) { return execute([&]{ runtime().destroy(w); }); }
int zionjsPostToWeb(ZionJSWindow* w,const char* event,const char* json) {
    return execute([&]{ runtime().window(w).post(event,json); });
}
int zionjsRunWindow(ZionJSWindow* w) {
    return invoke(-1,[&]{ return runtime().run(&runtime().window(w)); });
}
int zionjsRunLoop(void) { return invoke(-1,[]{ return runtime().run(nullptr); }); }
int zionjsQuitLoop(void) { return execute([]{ ZionJSRuntime::quitLoop(); }); }

int zionjsLoadTranslateTable(const char* path) {
    return execute([&] {
        if (!path || !*path) throw ZionJSError("Missing language path");
        auto file = std::filesystem::u8path(path);
        if (!file.is_absolute()) file=ZResources::localFile(ZResources::moduleDir(),path,".xml");
        runtime().languages().load(ZResources::read(file),file.stem().u8string());
    });
}
int zionjsSetTranslateLanuage(const char* lang) {
    return execute([&]{ runtime().languages().setLanguage(lang?lang:""); });
}
const char* zionjsGetTranslateTable(const char* lang) {
    return invoke<const char*>(nullptr,[&] {
        auto table = runtime().languages().table(lang);
        if (!table) throw ZionJSError("Translation table not loaded");
        return table->c_str();
    });
}
const char* zionjsGetTranslateString(const char* key,const char* fallback,const char* lang) {
    return invoke<const char*>(nullptr,[&] {
        if (!key) throw ZionJSError("Missing translation key");
        if (auto text = runtime().languages().lookup(key,lang)) return text->c_str();
        thread_local std::string missing;
        missing = fallback ? fallback : key;
        return missing.c_str();
    });
}
