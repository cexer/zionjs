**Start with a small window.** This page builds the counter example in four short files: XML describes the window, a template turns `message` into the button label, the page script forwards clicks to the C host, and the host keeps the count.

## 1. Start with the window: app.xml

Save this as `app/app.xml`. It uses built-in controls plus one small tag, `<counter>`.

```xml
<window buttons="min|max|close" title="Counter" size="360x130" min="320x120">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

<!-- COUNTER_SHOT -->

`<static id="total">0</static>` shows the current number. `message="+1"` on `<counter id="add" message="+1"/>` becomes the button label; the next template explains why it renders as a button. Clicking it does nothing yet; the script and host come next.

## 2. Make `<counter>` a button: counter.zut

Save this as `app/components/counter/counter.zut`. It is the complete template behind `<counter>`.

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

`<template name="counter">` tells ZionJS to generate this `<button>` for every `<counter>` tag. `#{message}` is evaluated while the template is compiled and inserts `+1` from the XML `message` attribute; `@{attributes}` forwards common attributes such as `id="add"` and `height="32"`. So `<counter id="add" height="32" message="+1"/>` becomes `<button type="button" id="add" height="32">+1</button>`. See [Authoring component templates](templates.html) for more template patterns and the [Template syntax reference](template-syntax.html) for the complete list.

## 3. Add page behavior: app.js

Save this as `app/app.js`. A click calls the host's `js-add` method synchronously; the host then sends a `native-count` event back to the page.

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

`$("#add").on("click", ...)` is an ordinary button click handler. Once clicked, `ZionJS.call("js-add", {})` sends a synchronous request from the page to the C host and waits for its reply; the host then calls `zionjsPostToWeb(window, "native-count", json)`, and that queued event invokes `ZionJS.on("native-count", ...)` to write the new number into `#total`.

## 4. Keep the count in C: main.c

The host owns the number. Save this as `main.c`:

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
    ZionJSWindowOptions opts = {0};
    opts.size = sizeof opts;
    opts.entry = "app/app.xml";
    opts.onWebCall = receive;
    opts.opaque = &count;
    ZionJSWindow* window = zionjsCreateWindow(&opts);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

After `+1` is clicked, the page calls `ZionJS.call("js-add", {})`; `receive` increments `count` and calls `zionjsPostToWeb(window, "native-count", json)`. That queued message triggers the page's `native-count` callback and updates `#total`. `zionjsRunWindow` shows the window and pumps its messages until it closes.

## Run it

In a source checkout, run `examples\counter\build.cmd` in a VS 2022 x64 command prompt, then start `build\counter\counter.exe`. The same four files are in [examples/counter](examples/counter/).

## Next steps

- Understand the whole design: [Concepts & architecture](concepts.html)
- Continue with counter in templates and components: [Authoring component templates](templates.html) · [Integrating components in business code](components.html)
- Connect counter to a C host and test it: [C host integration and testing](bridge.html)
- Look up syntax and APIs: [Template syntax reference](template-syntax.html) · [JavaScript API reference](javascript.html) · [C API reference](api.html)
- Inspect a control and try live edits with [zdevtools](zdevtools.html)
