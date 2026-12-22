#pragma once
#include "zionjs.h"
struct lua_Debug;

// Private preview extension shared by the SDK's inspector host and DLL.
// The callbacks borrow only C handles and are scoped to synchronous creation.
struct ZionJSDebugLoad {
    void* context;
    void (*line)(lua_State*,lua_Debug*);
    bool (*prepare)(void*,ZionJSWebView,void*,lua_State*,const char*);
};
struct ZionJSPreviewOptions {
    ZionJSWindowOptions options;
    ZionJSDebugLoad load;
};
#ifdef ZIONJS_BUILD
struct ZionJSLoadScope {
    static inline thread_local const ZionJSDebugLoad* current=nullptr;
    const ZionJSDebugLoad* previous;
    explicit ZionJSLoadScope(const ZionJSDebugLoad* load):previous(current) { current=load; }
    ~ZionJSLoadScope() { current=previous; }
};
#endif
