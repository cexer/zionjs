#ifndef ZIONJS_H
#define ZIONJS_H
#include <stdint.h>
#include <stddef.h>
#ifdef ZIONJS_BUILD
#define ZIONJS_API __declspec(dllexport)
#else
#define ZIONJS_API __declspec(dllimport)
#endif
typedef struct lua_State ZionJSLuaState;
#ifdef __cplusplus
namespace wke { class CWebView; }
typedef wke::CWebView* ZionJSWebView;
extern "C" {
#else
typedef void* ZionJSWebView;
#endif

/* Windows x64, UTF-8, all windows share one STA thread. zionjsQuitLoop, zionjsAlloc and zionjsFree may run on any thread.
   A callback returns borrowed JSON, valid until the next call. No cross-CRT free. */
#ifdef __cplusplus
class ZionJSWindow;
#else
typedef struct ZionJSWindow ZionJSWindow;
#endif
typedef const char* (__cdecl *ZionjsOnWebCall)(ZionJSWindow* window, const char* method,
                                          const char* args_json, void* opaque);
typedef ZionjsOnWebCall ZionJSWindowHandler; /* compatible callback spelling */
/* Per-window JS console. source is the console method; line is 0 when unknown. */
typedef void (__cdecl *ZionJSOnConsole)(ZionJSWindow* window, int level, const char* source,
                                       int line, const char* message, void* opaque);
typedef struct ZionJSWindowOptions {
    uint32_t size;             /* sizeof(ZionJSWindowOptions); zero-initialize the rest */
    const char* entry;         /* trusted XML file relative to zionjs.dll unless preview is enabled */
    ZionjsOnWebCall onWebCall;
    void* opaque;         /* Passed unchanged to both window callbacks. */
    ZionJSOnConsole onConsole; /* optional; independent of the process-wide log sink */
    int32_t preview; /* 1: trusted local absolute XML entry, no disk cache */
} ZionJSWindowOptions;

/* Keep ABI 1.0 until the first public release. High 16 bits: major, low 16: minor. */
#define ZIONJS_ABI_VERSION 0x00010000u
ZIONJS_API uint32_t __cdecl zionjsGetVersion(void);

/* UI thread. The process default is off and is sampled once per new window.
   Enabled windows use an in-memory render and load the developer probe. */
ZIONJS_API void __cdecl zionjsEnableDevTools(int enabled);
ZIONJS_API int __cdecl zionjsIsDevToolsEnabled(void);
/* UI thread. Open or focus the inspector of a debug-enabled window. */
ZIONJS_API int __cdecl zionjsOpenDevTools(ZionJSWindow* window);

/* Process-wide minimum level. Called synchronously on the emitting thread.
   source and message are borrowed UTF-8 strings, valid only during the call. */
typedef enum ZionJSLogLevel {
    ZIONJS_LOG_DEBUG   = 0,
    ZIONJS_LOG_INFO    = 1,
    ZIONJS_LOG_WARNING = 2,
    ZIONJS_LOG_ERROR   = 3
} ZionJSLogLevel;

typedef void (__cdecl *ZionJSOnLog)(int level, const char* source, int line,
                                    const char* message, void* opaque);
typedef struct ZionJSLogOptions {
    int level;
    ZionJSOnLog callback;
    void* opaque;
} ZionJSLogOptions;

/* Copies the options, not the pointed-to context. NULL disables logging.
   Returns 1 on success, 0 for an invalid level. */
ZIONJS_API int __cdecl zionjsSetLogOptions(ZionJSLogOptions* options);

/* Current Windows display language, e.g. zh_CN, zh_TW, fr_FR. Borrowed
   until the next call on this thread. Falls back to en_US on lookup failure. */
ZIONJS_API const char* __cdecl zionjsGetOSLanguage(void);

/* UI thread. UTF-8 XML path relative to the DLL or absolute.
   Load keeps other languages resident and does not change the selection.
   NULL/empty lang selects the current table. Returned UTF-8 is borrowed:
   copy before reloading a table or making another lookup. */
ZIONJS_API int __cdecl zionjsLoadTranslateTable(const char* path);
ZIONJS_API int __cdecl zionjsSetTranslateLanuage(const char* lang);
ZIONJS_API const char* __cdecl zionjsGetTranslateTable(const char* lang);
#ifdef __cplusplus
ZIONJS_API const char* __cdecl zionjsGetTranslateString(const char* key, const char* fallback, const char* lang = nullptr);
#else
ZIONJS_API const char* __cdecl zionjsGetTranslateString(const char* key, const char* fallback, const char* lang);
#endif

/* Caller-owned, uninitialized bytes. Zero size or failure returns NULL.
   Free exactly once with zionjsFree, never pass borrowed results or handles. */
ZIONJS_API void* __cdecl zionjsAlloc(size_t bytes);
ZIONJS_API void __cdecl zionjsFree(void* memory); /* NULL is a no-op */

ZIONJS_API ZionJSWindow* __cdecl zionjsCreateWindow(const ZionJSWindowOptions* options);
ZIONJS_API int __cdecl zionjsShowWindow(ZionJSWindow* window);
ZIONJS_API int __cdecl zionjsRunWindow(ZionJSWindow* window); /* show and pump until this window closes */
ZIONJS_API int __cdecl zionjsRunLoop(void); /* pump only; does not show windows */
ZIONJS_API int __cdecl zionjsQuitLoop(void); /* wake the current loop, leaving live windows intact */
ZIONJS_API int __cdecl zionjsDestroyWindow(ZionJSWindow* window);
/* UI thread: copy the UTF-8 event and JSON into the window queue for ZionJS.on.
   1 means queued, not delivered. This does not invoke onWebCall. */
ZIONJS_API int __cdecl zionjsPostToWeb(ZionJSWindow* window, const char* event, const char* json);
ZIONJS_API int __cdecl zionjsCloseWindow(ZionJSWindow* window); /* request WM_CLOSE */

/* Borrowed. Do not close, destroy, or retain beyond the window lifetime. */
ZIONJS_API void* __cdecl zionjsGetHwnd(ZionJSWindow* window);
ZIONJS_API ZionJSWebView __cdecl zionjsGetWebView(ZionJSWindow* window);
ZIONJS_API ZionJSLuaState* __cdecl zionjsGetLuaState(ZionJSWindow* window);
ZIONJS_API const char* __cdecl zionjsGetCacheState(ZionJSWindow* window); /* hit/written/memory */
ZIONJS_API const char* __cdecl zionjsGetLastError(void); /* UTF-8, thread-local */

/* Render without WKE. Result is borrowed until this thread's next parse.
   XML file names are relative to the DLL directory. No cache is written. */
ZIONJS_API const char* __cdecl zionjsParseTemplate(const char* xml);
ZIONJS_API const char* __cdecl zionjsParseTemplateFile(const char* entry);

#ifdef __cplusplus
}
#endif
#endif
