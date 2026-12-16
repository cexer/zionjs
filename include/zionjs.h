#ifndef ZIONJS_H
#define ZIONJS_H
#include <stdint.h>
#ifdef ZIONJS_BUILD
#define ZION_API __declspec(dllexport)
#else
#define ZION_API __declspec(dllimport)
#endif
typedef struct lua_State ZionLuaState;
#ifdef __cplusplus
namespace wke { class IWebView; }
typedef wke::IWebView* ZionWebView;
extern "C" {
#else
typedef void* ZionWebView;
#endif

/* Windows x64, UTF-8, all windows share one STA thread. Only zionQuitLoop is thread-safe.
   A callback returns borrowed JSON, valid until the next call. No cross-CRT free. */
typedef struct ZionWindow ZionWindow;
typedef const char* (__cdecl *ZionOnMessage)(ZionWindow* window, const char* method,
                                          const char* args_json, void* user);
typedef ZionOnMessage ZionWindowHandler; /* compatible callback spelling */
typedef struct ZionWindowOptions {
    uint32_t size;             /* sizeof(ZionWindowOptions); zero-initialize the rest */
    const char* entry;         /* trusted XML file relative to the directory containing zionjs.dll */
    ZionOnMessage onMessage;
    void* user;
} ZionWindowOptions;

ZION_API uint32_t __cdecl zionGetVersion(void);
ZION_API ZionWindow* __cdecl zionCreateWindow(const ZionWindowOptions* options);
ZION_API int __cdecl zionShowWindow(ZionWindow* window);
ZION_API int __cdecl zionRunWindow(ZionWindow* window); /* show and pump until this window closes */
ZION_API int __cdecl zionRunLoop(void); /* pump only; does not show windows */
ZION_API int __cdecl zionQuitLoop(void); /* wake the current loop, leaving live windows intact */
ZION_API int __cdecl zionDestroyWindow(ZionWindow* window);
ZION_API int __cdecl zionPost(ZionWindow* window, const char* event, const char* json);
ZION_API int __cdecl zionClose(ZionWindow* window); /* request WM_CLOSE */

/* Borrowed. Do not close, destroy, or retain beyond the window lifetime. */
ZION_API void* __cdecl zionGetHwnd(ZionWindow* window);
ZION_API ZionWebView __cdecl zionGetWebView(ZionWindow* window);
ZION_API ZionLuaState* __cdecl zionGetLuaState(ZionWindow* window);
ZION_API const char* __cdecl zionGetCacheState(ZionWindow* window); /* hit/written/memory */
ZION_API const char* __cdecl zionGetLastError(void); /* UTF-8, thread-local */

/* Render without WKE. Result is borrowed until this thread's next parse.
   XML file names are relative to the DLL directory. No cache is written. */
ZION_API const char* __cdecl zionParseTemplate(const char* xml);
ZION_API const char* __cdecl zionParseTemplateFile(const char* entry);

#ifdef __cplusplus
}
#endif
#endif
