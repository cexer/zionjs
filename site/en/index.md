**Start with a small window.** This page builds the counter example in four short files: XML describes the window, a template makes the `+1` button, the page script connects the button to the C host, and the host keeps the count.

## 1. Start with the window: app.xml

Save this as `app/app.xml`. It uses built-in controls plus one small reusable tag, `<counter>`.

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

<!-- COUNTER_SHOT -->

This XML produces the window above. `<static id="total">0</static>` shows the current number. `<counter id="add">+1</counter>` looks like a button because of the template in the next file. Clicking it does nothing yet; the script and host come next.

## 2. Make `<counter>` a button: counter.zut

Save this as `app/components/counter/counter.zut`. It is the complete template behind `<counter>`.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      {{ children() }}
    </button>
  </template>
</zui>
```

`@{attributes}` copies `id="add"`, `height="32"` and other common attributes onto the `<button>`; `{{ children() }}` inserts `+1`. So `<counter id="add" height="32">+1</counter>` becomes `<button type="button" id="add" height="32">+1</button>`. See [Template authoring](templates.html) for the full template syntax.

## 3. Add page behavior: app.js

Save this as `app/app.js`. It reacts to a click, asks the host to count, and updates the number when the host answers.

```js
ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("increment", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("count", function (value) {
        $("#total").text(value);
    });
});
```

These three calls are easy to mix up; the table shows who triggers each one and which direction it travels:

| Code | Trigger | Direction | What it does |
| --- | --- | --- | --- |
| `$("#add").on("click", ...)` | The user clicks `+1` | inside the page (DOM) | Runs the click handler |
| `ZionJS.call("increment", {})` | Called inside the click handler | page → C host, synchronous | Asks the host to increment and waits for its reply |
| `ZionJS.on("count", ...)` | The C host calls `zionjsPostToWeb(window, "count", ...)` | C host → page, queued | Receives the new number and writes it into `#total` |

## 4. Keep the count in C: main.c

The host owns the number. Save this as `main.c`:

```c
#include <zionjs.h>
#include <stdio.h>
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window, const char* method,
                                   const char* args, void* opaque) {
    if (strcmp(method, "increment")) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "count", json) ? "true" : "false";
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

Clicking `+1` calls `ZionJS.call("increment", {})`; `receive` increments `count` and calls `zionjsPostToWeb(window, "count", json)`. That queued message invokes the `ZionJS.on("count", ...)` callback and updates `#total`. `zionjsRunWindow` shows the window and pumps its messages until it closes.

## Run it

In a source checkout, run `examples\counter\build.cmd` in a VS 2022 x64 command prompt, then start `build\counter\counter.exe`. The same four files are in [examples/counter](examples/counter/).

## Next steps

- Understand the whole design: [Concepts & architecture](concepts.html)
- Write templates and reusable controls: [Template authoring](templates.html) · [Components & business integration](components.html)
- Change looks, language or call the full API: [Themes & adaptation](themes.html) · [Languages & localization](locale.html) · [C API reference](api.html) · [JavaScript & component API](javascript.html)
