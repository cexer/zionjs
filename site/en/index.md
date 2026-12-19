**A ZionJS application is a small, explicit stack.** A C host owns the window, the message loop and your data. XML describes the controls. ZUT compiles reusable templates to HTML. The page runtime (`ZUI`, `ZI18N`, jQuery) mounts components and exchanges JSON with the host. CSS themes skin that document from one shared description.

## How the framework fits together

| Layer | You write | ZionJS provides | Where it is explained |
| --- | --- | --- | --- |
| Host | C/C++ entry, callbacks and state | Window lifetime, one STA loop, ABI handles, JSON bridge | [Host C integration](bridge.html) · [C API reference](api.html) |
| View | `app.xml` with controls and data bindings | Parser, component resolution, generated HTML cache | [Template authoring](templates.html) · [Dynamic bindings](bindings.html) |
| Components | `.zut` templates, component scripts | Compiler, mounting, instance APIs, events | [Components & business integration](components.html) · [Component reference](window.html) |
| Page runtime | `ZionJS.ready` callbacks and UI rules | `ZionJS`, `ZUI`, `ZI18N`, jQuery, tiny plugins | [JavaScript & component API](javascript.html) |
| Appearance | Component styles and theme files | Cascade, per-component overrides, live switching | [Themes & adaptation](themes.html) |
| Distribution | Build and package scripts | LuaJIT cache, SDK layout, diagnostics | [Build, test & deploy](release.html) |

Read [Concepts & architecture](concepts.html) first for the full lifecycle and ownership rules. The examples below move in the same order as the framework: XML → template → instance → page behavior → host.

## Start with the simplest view

One file, one window. Save this as `app/app.xml` and point a host at it. There is no JavaScript to write yet.

```xml
<window title="Export" buttons="close">
  <vlayout padding="12" spacing="8">
    <div>Enter a <strong>project name</strong> and select a format.</div>
    <editbox id="name" height="28"/>
    <dropbox height="28"><item value="png">PNG</item></dropbox>
    <pushbutton height="30">Save</pushbutton>
  </vlayout>
</window>
```

The same gallery XML renders in all three built-in themes. Switch the preview to compare styles; see [Themes & adaptation](themes.html) for the CSS cascade and custom themes.

<!-- GALLERY_PREVIEW -->

## Add behavior: from a component to host data

### 1. Define a component template

A `.zut` file holds a template (HTML structure) and, when needed, a component script. Save this as `app/components/counter/counter.zut`. `@{root}` marks the interactive element, `@{attributes}` forwards common attributes, and `children()` inserts the caller's caption.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{root} @{attributes}>
      {{ children() }}
    </button>
  </template>

  <script for="counter">
    ZUI.install(function () {
      ZUI.component("counter", {
        mount: function (dom) {
          $(dom).on("click.counter", function () {
            ZUI.notify(dom, "increment", 1);
          });
          return {
            enable: function (yes) { $(dom).prop("disabled", !yes); }
          };
        },
        unmount: function (dom) {
          $(dom).off(".counter");
        }
      });
    });
  </script>
</zui>
```

### 2. Declare an instance

XML chooses the component by tag name and supplies its parameters. Each instance keeps its own state and public API.

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

### 3. Bind the page script

`ZionJS.ready` runs after the language table and runtime are ready. The page listens for the component event, calls the host synchronously, and later receives the host's queued event. This is the complete business loop; see [Components & business integration](components.html) for shared state, lifecycle and error rules.

```js
ZionJS.ready(function () {
    var button = $counter("#add");
    button.dom.on("increment", function () {
        button.enable(false);
        if (!ZionJS.call("increment", {})) {
            button.enable(true);
            ZionJS.log("error", "Post failed");
        }
    });
    ZionJS.on("count", function (value) {
        $("#total").text(value);
        $("#add").counter.enable(true);
    });
});
```

### 4. Open the window from C

The host receives `increment`, returns synchronously and posts the next value back to the page. `zionjsRunWindow` shows the window and pumps its messages until it closes.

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

## Choose your path

- **Understand the architecture first:** [Concepts & architecture](concepts.html) explains the runtime lifecycle, data flow, threading, ownership and trust model. Return here for runnable examples.
- **Author templates and UI:** [Template authoring](templates.html) goes from the first template to Lua, fragments and overrides. [Dynamic bindings](bindings.html) covers `eval:`, `attr:` and `call:` conditions.
- **Build reusable controls and consume them in business code:** [Components & business integration](components.html) covers module vs instance state, public APIs, events, updates and cleanup, then shows how host calls and queued events connect to C. Use the [JavaScript & component API](javascript.html) and [Component reference](window.html) when you need exact signatures, parameters and events.
- **Adapt appearance and language:** [Themes & adaptation](themes.html) explains the style cascade, component resource declarations, custom themes and runtime switching. [Languages & localization](locale.html) covers tables, fallback rules and live language changes.
- **Integrate a C host or ship an SDK:** [Host C integration](bridge.html) walks through the full bridge; [C API reference](api.html) lists every exported function, type and ownership rule. [Build, test & deploy](release.html) covers zmake/VS builds, tests, packaging and runtime layout.

Download the x64 SDK from [GitHub Releases](https://github.com/cexer/zionjs/releases/latest). The complete [gallary.xml](bin/tests/gallary.xml) example and the [counter example](examples/counter/) are in the repository.
