## Window ownership

Initialize ZionJSWindowOptions to zero, set size, entry, onWebCall and opaque. Create windows on one STA thread. zionjsRunWindow shows one window and pumps until it closes. The loop releases closed windows. For multiple windows call zionjsShowWindow for each, then zionjsRunLoop. Explicitly call zionjsQuitLoop to stop that loop. A quit leaves open windows alive. Request a close with zionjsCloseWindow and use zionjsDestroyWindow only on a live handle.

## Two directions

```js
ZionJS.ready(function () {
    ZionJS.on("progress", function (data) {
        document.getElementById("status").textContent = data.percent + "%";
    });
    ZionJS.call("start", {job: 7});
});
```

A call invokes onWebCall synchronously. Inspect method and args, validate JSON and return a borrowed UTF-8 JSON string valid through the return. Return NULL for an unhandled command. Keep slow work out of the handler. Post the result on the UI thread.

```c
zionjsPostToWeb(window, "progress", "{\"percent\":50}");
```

The post copies both strings. A successful return means queued. It does not invoke onWebCall. One listener per name is retained. Register handlers before sending work.

## Lifetime and diagnostics

The HWND, WKE view and Lua state returned by zionjsGetHwnd, zionjsGetWebView and zionjsGetLuaState belong to the window. Do not close them or retain them after destruction. Pair zionjsAlloc with zionjsFree for shared buffers. Read [the C header](include/zionjs.h) for callback signatures and [ZTrayIt](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp) for an external message pump.
