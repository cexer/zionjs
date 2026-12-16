#ifndef ZIONJS_H
#define ZIONJS_H
#include <stdint.h>
#ifdef ZIONJS_BUILD
#define ZION_API __declspec(dllexport)
#else
#define ZION_API __declspec(dllimport)
#endif
#ifdef __cplusplus
extern "C" {
#endif

/* Windows x64, UTF-8, one window per process. Call on the creating STA thread.
   A callback returns borrowed JSON, valid until the next call. No cross-CRT free. */
typedef struct ZionWindow ZionWindow;
typedef const char* (__cdecl *ZionHandler)(ZionWindow* window, const char* method,
                                          const char* args_json, void* user);
typedef struct ZionOptions {
    uint32_t size;             /* sizeof(ZionOptions); zero-initialize the rest */
    const char* entry;         /* trusted XML file relative to the zion/ resource directory beside zionjs.dll */
    int32_t width, height;     /* logical pixels; zero selects a default */
    int32_t min_width, min_height;
    int32_t classic;
    ZionHandler on_message;
    void* user;
} ZionOptions;

ZION_API uint32_t __cdecl ZionVersion(void);
ZION_API ZionWindow* __cdecl ZionCreate(const ZionOptions* options);
ZION_API void* __cdecl ZionGetHWND(ZionWindow* window);
ZION_API int __cdecl ZionRun(ZionWindow* window); /* 0 closed, -1 error */
ZION_API int __cdecl ZionPost(ZionWindow* window, const char* event, const char* json);
ZION_API int __cdecl ZionClose(ZionWindow* window);
ZION_API int __cdecl ZionDestroy(ZionWindow* window); /* after ZionRun returns */
ZION_API const char* __cdecl ZionLastError(void); /* thread-local, borrowed */
ZION_API const char* __cdecl ZionCacheState(ZionWindow* window); /* hit/written/memory */

#ifdef __cplusplus
}
#endif
#endif
