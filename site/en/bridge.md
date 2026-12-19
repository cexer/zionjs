**The C host owns the window and the application state.** This chapter keeps using the counter: open its window from C, let the page request a count with `js-add`, send the result back with `native-count`, and finish with multiple windows, logging and how to test the integration. For signatures and return values see the [C API reference](api.html).

## 1. Open the counter window from C

Copy the SDK `bin/` into your project, keeping the DLLs and the `zionjs/` resource tree; place `include/` and `lib/` beside `bin/`. The window and template are the same four files as the [minimal demo](index.html), placed under `app/`:

```xml
<window buttons="min|max|close" title="Counter" size="360x130" min="320x120">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

`app/components/counter/counter.zut` turns `<counter>` into a button:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      #{message}
    </button>
  </template>
</zui>
```

`main.c` only needs to create the window and run the message loop to show the UI:

```c
#include <zionjs.h>
#include <stdio.h>

int main(void) {
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";

    ZionJSWindow* window = zionjsCreateWindow(&options);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

Build and run from a VS 2022 x64 native tools command prompt:

```bat
cl /nologo /utf-8 /std:c17 /Iinclude main.c lib\zionjs.lib /Febin\counter.exe
bin\counter.exe
```

Zero-initialize `ZionJSWindowOptions`, then set `size` to the struct size. `entry` resolves relative to `zionjs.dll` by default, so `app/app.xml` must live in the same directory tree as the DLLs. `zionjsCreateWindow` reads and compiles the XML and templates and returns a window handle while the page is not ready yet; `zionjsRunWindow` shows the window and pumps messages, returning `0` on normal close after releasing the window and `-1` on error. After any failure call `zionjsGetLastError()` immediately for the thread-local error text.

## 2. Page calls the host: js-add

Save `app/app.js`; clicking the button asks the host to add one synchronously:

```js
ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("js-add", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("native-count", function (value) {
        $("#total").text(value);
    });
});
```

`ZionJS.ready` runs once the language table and page runtime are ready. `$("#add").on("click", ...)` is an ordinary DOM click handler; on click it calls `ZionJS.call("js-add", {})`, the synchronous page → C host channel. The runtime passes method name `"js-add"` and JSON arguments `{}` to `onWebCall`, and the page waits for the callback to return. Add a callback and store the count in `main.c`:

```c
#include <zionjs.h>
#include <stdio.h>
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window, const char* method,
                                   const char* args, void* opaque) {
    if (strcmp(method, "js-add")) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "native-count", json) ? "true" : "false";
}

int main(void) {
    unsigned count = 0;
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";
    options.onWebCall = receive;
    options.opaque = &count;

    ZionJSWindow* window = zionjsCreateWindow(&options);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

`opaque` is the context pointer you put in the creation options; the framework passes it back unchanged to every window callback, here pointing at `count`. `receive` handles only `"js-add"` and returns `NULL` for other methods, so `ZionJS.call` gets a false value and logs the error. The returned string is borrowed until the next call; the example returns a literal. If you build a return value dynamically, keep its buffer valid. Synchronous callbacks should return quickly; move slow work to a worker thread and, when finished, verify the window is still alive before posting back on the UI thread.

## 3. Host posts to the page: native-count

Before returning `"true"`, `receive` calls `zionjsPostToWeb(window, "native-count", json)`. This copies the event name and JSON into a queue and returns immediately without interrupting the synchronous call; after `ZionJS.call` unwinds, the queued `native-count` event reaches the page and invokes:

```js
ZionJS.on("native-count", function (value) {
    $("#total").text(value);
});
```

The `value` received by the page is the host's JSON argument parsed; `ZionJS.on` keeps one handler per event name per document, so share it with a dispatcher inside the page when several consumers need it. `zionjsPostToWeb` returning `1` means queued, not delivered. Keep the directions straight: page → host is `ZionJS.call`/`onWebCall` (synchronous request); host → page is `zionjsPostToWeb`/`ZionJS.on` (queued notification).

## 4. Multiple windows, closing and logging

All windows are created and operated on the same STA UI thread. Create several entries, call `zionjsShowWindow` for each, then call `zionjsRunLoop` once; the shared loop keeps waiting after the last window closes, so the host calls `zionjsQuitLoop` when it decides to exit (this may be called from another thread) while remaining windows stay valid. Request a normal close with `zionjsCloseWindow`; release a still-live window explicitly with `zionjsDestroyWindow`, and never touch a released handle. An existing Win32 message loop can be kept, but ZionJS messages must be dispatched on the UI thread. See [ZTrayIt's host code](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp) for a complete example.

Set `options.onConsole` to receive only one window's JavaScript console, or define a `ZionJSOnLog` callback and register it through `ZionJSLogOptions` for process-wide logging:

```c
static void __cdecl logLine(int level, const char* source, int line,
                            const char* message, void* opaque) {
    fprintf((FILE*)opaque, "[%d] %s:%d %s\n", level, source, line, message);
}
```

```c
ZionJSLogOptions logs = { ZIONJS_LOG_INFO, logLine, stderr };
if (!zionjsSetLogOptions(&logs)) return 1;
```

Callbacks run synchronously on the emitting thread; `source` and `message` are valid only during the call, so copy them before returning if you keep them. Disable logging with `zionjsSetLogOptions(NULL)` before freeing the context. Pages report with `ZionJS.log("warning", "Missing value")` or `console.*`.

## 5. Test the host integration

At minimum, verify these paths when integrating a host:

- **Happy path:** build, click `+1`, and confirm the number changes from `0` to `1` and then `2`; confirm the method name is `js-add` and the return event name is `native-count`.
- **Unknown method:** temporarily call a name the host does not handle from page script; `onWebCall` should return `NULL`, `ZionJS.call` should return a false value, and the page should take its error branch.
- **Failure reporting:** point `entry` at a missing XML or remove a template, confirm `zionjsCreateWindow` returns `NULL`, then call `zionjsGetLastError()` for the error text.
- **Closing:** close via the window button or `zionjsCloseWindow` and confirm `zionjsRunWindow` returns `0`; in shared-loop mode confirm `zionjsDestroyWindow` releases the window and the handle is not used afterwards.
- **Multiple windows:** open two windows, confirm each has its own page and count, closing one does not affect the other, and the host decides when to quit.
- **Logging and console:** enable `onConsole` or `ZionJSLogOptions` and confirm `ZionJS.log`/`console.error` from the page reach the appropriate receiver.

The repository's automated checks cover these paths too: `python -B tests/smoke.py` exercises native window creation, bridging, languages and logging under real WKE; `python -B site/check_examples.py` runs the documented counter examples against the local DLL/WKE. Both launch windows, so unattended runs should use a dedicated test session away from the active desktop; see [Build, test & deploy](release.html) for desktop isolation rules.

## 6. Integration checklist and complete reference

Final checks before shipping a host:

- **Threading:** create and operate all windows on one STA UI thread that also pumps the message loop; only `zionjsQuitLoop`, `zionjsAlloc` and `zionjsFree` may be called from other threads.
- **Strings and buffers:** UTF-8 everywhere; values are borrowed unless stated otherwise. `zionjsPostToWeb` copies event names and JSON; the `onWebCall` return string is valid only until the next callback/call; copy log text before the callback returns.
- **Errors:** check `NULL`, `0` and `-1` returns and read `zionjsGetLastError()` immediately; pages report with `ZionJS.log` or `console.*`, received through log options or `onConsole`.
- **Lifetime:** `zionjsRunWindow` already releases the window on normal close, so do not destroy it twice; in `zionjsShowWindow` + shared `zionjsRunLoop` mode release with `zionjsDestroyWindow`. Never use handles after release.
- **Reference:** the [C API reference](api.html) lists every exported function, struct field, callback and ownership rule; page-side APIs are in the [JavaScript API reference](javascript.html); template syntax is in the [Template syntax reference](template-syntax.html); builds, packaging and publishing are in [Build, test & deploy](release.html).
