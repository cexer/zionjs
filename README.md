# ZionJS

[简体中文](README.zh_CN.md) · [Documentation](https://cexer.github.io/zionjs/) · [Counter example](examples/counter/)

Build a Windows x64 desktop tool from a C host, an XML view and a few lines of JavaScript. ZionJS turns local component templates into HTML, renders them inside a Win32 window and passes JSON between the view and your application. The host keeps control of business data, the message loop and the window lifetime.

[Download the x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [JavaScript API](https://cexer.github.io/zionjs/javascript.html) · [Template syntax](https://cexer.github.io/zionjs/templates.html) · [C API and events](https://cexer.github.io/zionjs/bridge.html) · [C reference](https://cexer.github.io/zionjs/api.html) · [Languages](https://cexer.github.io/zionjs/locale.html) · [Themes](https://cexer.github.io/zionjs/themes.html)

The same [gallary.xml](bin/tests/gallary.xml) supports **Win98**, **Windows XP (Luna Blue)** and **Modern**. Click **Theme** once in the default Win98 gallery to preview XP. Set `theme="winxp"` on `window` or call `ZUI.theme("winxp")` at runtime. Modern uses `theme="modern"`.

See [Themes and component styles](https://cexer.github.io/zionjs/themes.html). Shared theme files such as `themes/modern.css` set document colors and fonts. Each component keeps its base styles and overrides beside the template and explicitly declares them with tags such as `<style for="gridbox" theme="modern" src="gridbox.modern.css"/>`.

Each component has its own tab. Choose one on the left and interact with it in the middle. The shared event log on the right keeps the latest 200 entries across tabs. Run `bin\tests.exe overview.xml` for the compact example used in the component reference.

[![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png)

| Windows XP · Luna | Modern |
| --- | --- |
| [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png) | [![ZionJS · Modern](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=en_US
bin\tests.exe gallary.xml --lang=en_US --alternate
```

## Why this stack

- **One process.** [WKE](https://github.com/cexer/wke) embeds WKE / WebKit directly. A compact settings panel can open without starting a separate browser process.
- **Fast repeat launches.** [pugixml](https://pugixml.org/) reads XML. [LuaJIT](https://luajit.org/) compiles ZUT templates and caches the expanded HTML next to the XML. A cache hit skips template expansion. [cJSON](https://github.com/DaveGamble/cJSON) handles bridge data.
- **Reusable views.** Use the same component in multiple windows. Horizontal and vertical layouts handle everyday forms. [AutoLayout](https://github.com/lume/autolayout) and Kiwi solve optional VFL constraints. Their solver is only included when needed.

Use trusted local files and ES5. This legacy WebKit shares the host process and cannot isolate untrusted web pages. A renderer crash can end the host.

## Start in three steps

1. Clone the repository. Run `bin\tests.exe` for the gallery’s **All components** tab, `bin\tests.exe hello.xml` for Hello, or `bin\tests.exe controls.xml` for a grid with row actions. The checked-in Release binaries work without a frontend build.
2. Open an **x64 Native Tools Command Prompt for VS 2022** at the repository root. Run `examples\counter\build.cmd` then `build\counter\counter.exe`. Click **+1** to see the native count.
3. In your own project include [zionjs.h](include/zionjs.h), link `lib/zionjs.lib` and place the six DLLs and the entire `bin/zionjs/` directory next to your EXE. Place your XML and JS in `app/` there. Entry paths are relative to the DLL.

For a complete application, see [ZTrayIt](https://github.com/cexer/ztrayit). Follow [the host adapter](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp) into [the window declaration](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml). The tray owns the loop and hides the window on close.

**Preview an XML file.** Drag a trusted local .xml file onto any tests.exe window. Each document with a single `<window>` root opens in a separate window. Scripts, styles and icons resolve beside that XML. Preview renders in memory and leaves existing HTML untouched. Errors are logged under bin/log. Only preview files you trust, since their scripts run with the native bridge.

## XML and ZUT

Start with a `window` root. Native HTML and framework controls can appear side by side. Use `button` for a native button and `pushbutton` for a ZionJS button.

The [window](https://cexer.github.io/zionjs/window.html) provides a borderless content panel. Use `vlayout` to stack controls as shown below, or `hlayout` to place them side by side. Wrap a layout in `<panel border="true">` for a frame matching the current theme’s tab content.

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

In `.zut`, `#{expr}` escapes output, `?{expr}` makes an attribute optional, `if="?{expr}"` guards the whole element and `@{name}` includes a template. Both `{{ code }}` and `{% code %}` execute Lua statements without emitting the return value.

## One click, end to end

**Define the component.** Save `app/components/counter.zut` beside the executable. The window XML supplies the caption and dimensions. Lua produces the button markup. `@{root}` identifies the mount target and `@{attributes}` forwards the ID and height. The component emits an `increment` event. The application decides what to do with it.

In a `.zut` file, `<template>` and `<script>` directly under `<zui>` take raw HTML, Lua or JS without CDATA wrappers. Outer attributes, default instances and `app.xml` follow XML rules. See [ZUT body rules](https://cexer.github.io/zionjs/templates.html).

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

**Declare** the instance in `app/app.xml`. The window creates the HTML document and title bar. The label takes the remaining height.

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

**Bind** the click in `app/app.js`. The call returns a JSON boolean synchronously. The queued count arrives through a separate event.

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

`ZUI.install` immediately calls the module function with this document’s `ZUI`. `ZUI.component` registers behavior and `mount` returns an API for each instance. `$counter("#add")` and `$("#add").counter` return the same object. Use `button.dom` to listen through jQuery. The example disables the button until the host sends the updated count.

After registration, shared functions and state live under the component name. For example, `ZUI.gridbox.cancelDrag()` cancels the active column drag in this document, while `$gridbox("#files").widths()` reads the widths of one grid.

Follow [Build a component](https://cexer.github.io/zionjs/components.html) to explore two independent instances, shared modules, updates and cleanup. The [JavaScript reference](https://cexer.github.io/zionjs/javascript.html) lists framework and component methods separately.

**Load** the window in C. The callback receives the host pointer unchanged. Posting copies the JSON bytes, so the local buffer may expire. Closing the window ends this loop.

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

## Languages and deployment

Load [language tables](bin/tests/en_US.xml) with `zionjsLoadTranslateTable`, then select one with `zionjsSetTranslateLanuage` (current ABI spelling). `zionjsGetOSLanguage()` returns the Windows display language. The demos choose `zh_CN` for Chinese and `en_US` otherwise. Bind `label="hello.greet"` in XML. Use `ZI18N.get(key, fallback)` for a live host lookup, `ZI18N.text(key)` for a cached lookup and `ZionJS.on("languageChanged", fn)` to refresh derived text.

Open [zionjs-vs2022.sln](zionjs-vs2022.sln) and select `dll-release | x64` to build directly in Visual Studio. To regenerate the project files, rebuild with VS 2022 and zmake on PATH using `build.bat r`. Run `python -B tests/smoke.py` to verify and `python -B tools/package.py` for a versioned SDK. Check `zionjsGetLastError()` on failure. Sample logs append to `bin/log/tests-YYYY-MM-DD.log`.

Original code uses [0BSD](LICENSE). See [third-party notices](licenses/) including [WKE](licenses/wke/NOTICE.txt). Review the LGPL source and redistribution requirements and Microsoft runtime terms before distributing your application.

[WKE header notice](licenses/wke/wke.LICENSE.txt) declares LGPL without a version. [SwinX](https://gitee.com/setoutsoft/swinx/blob/3b4d72c3358f253e90bac79339b4889a928e4d23/license_EN.txt) requires a paid commercial license when used. The native Windows build disables SwinX.

## Dynamic attributes

Menu items can depend on the current row. Use `visible="eval:data.hasProfile"` for an expression, `attr:invoke` to read a DOM attribute or `call:canOpen` to call a local or window-global function. Use trusted templates only. See [menu items and scope](https://cexer.github.io/zionjs/menuitem.html).

## Component index

**Window**

[window](https://cexer.github.io/zionjs/window.html) · [panel](https://cexer.github.io/zionjs/panel.html) · [groupbox](https://cexer.github.io/zionjs/groupbox.html) · [statusbar](https://cexer.github.io/zionjs/statusbar.html)

**Layout**

[hlayout](https://cexer.github.io/zionjs/hlayout.html) · [vlayout](https://cexer.github.io/zionjs/vlayout.html) · [tilelayout](https://cexer.github.io/zionjs/tilelayout.html) · [autolayout](https://cexer.github.io/zionjs/autolayout.html) · [hsplitter](https://cexer.github.io/zionjs/hsplitter.html) · [vsplitter](https://cexer.github.io/zionjs/vsplitter.html)

**Forms**

[static](https://cexer.github.io/zionjs/label.html) · [pushbutton](https://cexer.github.io/zionjs/button.html) · [editbox](https://cexer.github.io/zionjs/input.html) · [checkbox](https://cexer.github.io/zionjs/check.html) · [dropbox](https://cexer.github.io/zionjs/select.html) · [dropbox / item](https://cexer.github.io/zionjs/option.html) · [slider](https://cexer.github.io/zionjs/slider.html) · [imagebox](https://cexer.github.io/zionjs/image.html) · [editbox (multiline)](https://cexer.github.io/zionjs/textbox.html)

**Data**

[gridbox](https://cexer.github.io/zionjs/grid.html) · [column](https://cexer.github.io/zionjs/column.html) · [row](https://cexer.github.io/zionjs/row.html) · [cell](https://cexer.github.io/zionjs/cell.html) · [listbox](https://cexer.github.io/zionjs/listbox.html) · [listbox / item](https://cexer.github.io/zionjs/listitem.html)

**Navigation**

[tabstrip](https://cexer.github.io/zionjs/tabstrip.html) · [tablayout](https://cexer.github.io/zionjs/tablayout.html) · [tab](https://cexer.github.io/zionjs/tab.html)

**Dialogs and menus**

[messagebox](https://cexer.github.io/zionjs/confirm.html) · [menubox](https://cexer.github.io/zionjs/menu.html) · [menubox / item](https://cexer.github.io/zionjs/menuitem.html) · [separator](https://cexer.github.io/zionjs/menusep.html)

**Framework parts**

[attributes](https://cexer.github.io/zionjs/attributes.html) · [root](https://cexer.github.io/zionjs/root.html) · [titlebar](https://cexer.github.io/zionjs/titlebar.html) · [tooltip](https://cexer.github.io/zionjs/tooltip.html)
