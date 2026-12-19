**The C host owns the window and the application state.** The XML declares the controls. JavaScript handles user input and calls the host. Start by opening one window, then add communication in each direction. For signatures and return values, see the [C API reference](api.html).

## Concept: one owner, two channels

ZionJS deliberately keeps the host small and explicit. Before writing code, map your responsibility boundary:

| Concern | Owner | Rule |
| --- | --- | --- |
| Window creation, show/hide, message loop | C host | Call `zionjsCreateWindow`; display with `zionjsRunWindow` or `zionjsShowWindow` + `zionjsRunLoop`. Never block the UI thread. |
| Business data and commands | C host | Answer `onWebCall(window, method, args_json, opaque)` synchronously with JSON or `NULL`. Keep strings borrowed until the next call. |
| Page behavior and wiring | Page JavaScript | Run inside `ZionJS.ready`; call `ZionJS.call(method, args)` for commands/queries and register `ZionJS.on(event, fn)` for host pushes. |
| Host-to-page push | C host | `zionjsPostToWeb(window, event, json)` copies strings and enqueues; return value 1 means queued, not delivered. |
| Lifetime and cleanup | C host | Close with `zionjsCloseWindow` or destroy with `zionjsDestroyWindow`; a normal `zionjsRunWindow` return releases that window—do not destroy it again. |

The five numbered steps below build one complete program in that order: open a window, call C from JS, push an event back, handle multiple windows and logs, then use the reference for every remaining function.

## 1. Open a window from C

Copy the SDK’s `bin/` directory into your project with its DLLs and `zionjs/` resources intact. Keep `include/` and `lib/` beside it. Save this as `bin/app/app.xml`.

```xml
<window title="Hello" size="480x320" buttons="close">
  <static>Hello, ZionJS</static>
</window>
```

Save the following complete program as `main.c` in the project root.

```c
#include <stdio.h>
#include <zionjs.h>

int main(void) {
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";

    ZionJSWindow *window = zionjsCreateWindow(&options);
    if (!window) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    if (zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

Run these commands from the project root in an x64 Native Tools Command Prompt for VS 2022. The window displays “Hello, ZionJS”. Close it to return to the prompt.

```bat
cl /nologo /utf-8 /std:c17 /Iinclude main.c lib\zionjs.lib /Febin\hello.exe
bin\hello.exe
```

### What each call does

1. `ZionJSWindowOptions` carries the creation parameters. Zero-initialize it and set `size` to its byte size. By default `entry` is relative to `zionjs.dll`. With `preview = 1` use an absolute local XML path for an in-memory preview.
2. `zionjsCreateWindow` reads the XML and starts WKE. A non-NULL handle identifies the window. NULL means creation failed.
3. `zionjsRunWindow` shows the window and runs the message loop. A normal close returns 0 and releases the window. A failure returns -1. Do not destroy the handle again after a normal close.
4. `zionjsGetLastError` supplies the current thread’s error string. Read it as soon as a call fails.

## 2. Send a request from JavaScript to C

Replace `app.xml` with this version and put `app.js` beside it. Each click will ask C to increment a counter.

```xml
<window title="Counter" size="480x320" buttons="close">
  <script src="app.js"/>
  <vlayout padding="16" spacing="8">
    <pushbutton id="add" height="30">+1</pushbutton>
    <static id="total">0</static>
  </vlayout>
</window>
```

Add this function above `main` and include `<string.h>`. The callback runs synchronously. The host receives a method name and JSON arguments. Returning NULL leaves the method unhandled.

```c
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window,
        const char* method, const char* args_json, void* opaque) {
    if (strcmp(method, "increment") != 0) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "count", json) ? "true" : "false";
}
```

Insert these lines inside `main` before `zionjsCreateWindow`. The host owns `count`. Its address stays valid throughout the loop. The framework forwards `opaque` unchanged to callbacks for this window.

```c
unsigned count = 0;
options.onWebCall = receive;
options.opaque = &count;
```

## 3. Deliver a C event to the page

Save this code in `app.js`. Register the listener before enabling the button. Rebuild with the same command and click **+1**.

```js
ZionJS.ready(function () {
    var total = $("#total");
    ZionJS.on("count", function (value) {
        total.text(value);
    });
    $("#add").on("click", function () {
        var queued = ZionJS.call("increment", {});
        if (!queued) ZionJS.log("error", "Could not queue count");
    });
});
```

The first click produces two results. `ZionJS.call` returns the boolean `true` as soon as C queues the event. Later the `count` listener receives the number `1` and updates the text. `zionjsPostToWeb` copies the event name and JSON, so the local `json` buffer is safe here. The callback’s return string has a different lifetime. Use a string literal or host storage valid until the next call.

Keep work in the callback short. For long tasks, return promptly, run the work in the background and post the result from the owning UI thread after checking that the window is still alive.

## 4. Multiple windows and shutdown

Create every window on the same STA thread. Call `zionjsShowWindow` for each one, then `zionjsRunLoop` once. The shared loop continues after the last window closes. Arrange for the host to call `zionjsQuitLoop` when it wants to stop. This function can run on another thread and leaves live windows intact.

Use `zionjsCloseWindow` to request a normal close. Use `zionjsDestroyWindow` to release a live window explicitly. If your application already has a Win32 loop, dispatch messages for the entire UI thread. See [ZTrayIt’s host](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp).

## 5. Capture diagnostic messages

Use `options.onConsole` for one window’s JavaScript console. For a process-wide log sink, define this function above `main`.

```c
static void __cdecl logLine(int level, const char* source, int line,
                            const char* message, void* opaque) {
    fprintf((FILE*)opaque, "[%d] %s:%d %s\n", level, source, line, message);
}
```

Register before creating windows. Set the minimum level to DEBUG, INFO, WARNING or ERROR using the corresponding constants. The callback runs on the thread that logs the message. Copy any text you need to keep.

```c
ZionJSLogOptions logs = { ZIONJS_LOG_INFO, logLine, stderr };
if (!zionjsSetLogOptions(&logs)) return 1;
```

Call `zionjsSetLogOptions(NULL)` before releasing the log context. See the [C reference](api.html) for the full list of functions.

## 6. Host integration checklist and complete reference

Before running a host, check these invariants:

- **Threading:** create and operate every window on one STA UI thread; pump all messages on that thread, including the hidden timer window. Only `zionjsQuitLoop`, `zionjsAlloc` and `zionjsFree` may run on another thread.
- **Strings and buffers:** all strings are UTF-8 and borrowed unless copied. `zionjsPostToWeb` copies its event name and JSON; the `onWebCall` return string is only valid until the next callback/call; copy log messages inside their callback.
- **Error handling:** check `NULL`/`0`/`-1` return values and read `zionjsGetLastError()` immediately (thread-local). In the page, use `ZionJS.log(level, message)` or `console.*` and receive messages through `ZionJSLogOptions`/`onConsole`.
- **Lifecycle:** `zionjsRunWindow` releases a normally closed window; with `zionjsShowWindow` + shared `zionjsRunLoop`, call `zionjsDestroyWindow` when done and arrange `zionjsQuitLoop` to stop the loop. Never use a handle after release.
- **Reference coverage:** the [C API reference](api.html) lists every exported function (window lifetime, events/diagnostics, template/cache parsing, host handles, languages, memory), every struct/callback field and the ownership table. For page-side calls, see the [JavaScript & component API](javascript.html); for build and distribution see [Build, test & deploy](release.html).
