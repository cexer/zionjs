# ZionJS

[简体中文](README.zh_CN.md) · [Documentation](https://cexer.github.io/zionjs/) · [Counter example](examples/counter/)

ZionJS builds a Windows x64 desktop UI from one C host, one XML view and small LuaJIT component templates. The host owns the window, the message loop and your business data; ZionJS compiles the view to HTML, renders it with embedded WKE/WebKit and carries JSON between the page and C.

[Download the x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [Documentation](https://cexer.github.io/zionjs/) · [C API reference](https://cexer.github.io/zionjs/api.html) · [JavaScript API reference](https://cexer.github.io/zionjs/javascript.html)

## How the framework fits together

- **C host:** you write the entry point, callbacks, state and message loop; ZionJS provides window lifetime, one STA loop, the C ABI and JSON bridge.
- **XML view:** you write `app.xml` with controls, layout and binding attributes; ZionJS provides the parser, component resolution and HTML cache.
- **Templates and components:** you write `.zut` templates, component scripts and public APIs; ZionJS provides the LuaJIT compiler, mounting, instance accessors and events.
- **Page runtime:** you write `ZionJS.ready` wiring and UI rules; ZionJS provides `ZionJS`, `ZUI`, `ZI18N`, bundled jQuery and layout.
- **Appearance and language:** you write CSS styles/themes and translation tables; ZionJS provides the cascade, per-component theme overrides and runtime switching.
- **Distribution:** you write build, packaging and host adapter code; ZionJS provides SDK layout, diagnostics and cache keys.

## Quick start

1. Clone the repository and run the checked-in Release binaries. `bin\tests.exe` opens the component gallery; `bin\tests.exe hello.xml` opens a minimal XML window; drag any trusted local XML file onto a `tests.exe` window to preview it in memory.
2. Build the counter sample in an **x64 Native Tools Command Prompt for VS 2022** at the repository root: run `examples\counter\build.cmd`, then `build\counter\counter.exe`. The zip contains `include/` and `lib/`; for your own project copy the six runtime DLLs and the complete `bin/zionjs/` tree next to your EXE and put your XML and JS in `app/`. Entry paths are relative to `zionjs.dll`.
3. Read the host guide, then run [Host C integration and testing](https://cexer.github.io/zionjs/bridge.html) and [C API reference](https://cexer.github.io/zionjs/api.html) beside your first window.

The gallery XML supports **Win98** (default), **Windows XP (Luna Blue)** and **Modern**: set `theme="winxp"`/`theme="modern"` on `window` or call `ZUI.theme("winxp")` at runtime. Component base styles and theme overrides live beside each `.zut`; shared theme files live under `bin/zionjs/themes/`.

| Win98 | Windows XP · Luna | Modern |
| --- | --- | --- |
| [![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png) | [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png) | [![ZionJS · Modern](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=en_US
bin\tests.exe gallary.xml --lang=en_US --alternate
```

The compact [gallary.xml](bin/tests/gallary.xml) and [counter example](examples/counter/) are in the repository. Each component has its own tab in the gallery; the shared event log keeps the latest 200 entries. Run `bin\tests.exe overview.xml` for the compact overview used in the component reference.

## Inspect a live window with zdevtools

Extract the [x64 SDK](https://github.com/cexer/zionjs/releases/latest) and press **F12** in `bin/tests.exe`. Alternatively, start `bin/zdevtools.exe` and open `bin/tests/gallary.xml`. Choose **Pick** and click the gallery search box. The inspector connects its XML declaration to the live HTML, box model and layout rules. In **Console**, run `$0.id` to check which element you selected.

Drop your own trusted XML onto either window. Double-click a property or CSS value to try a change. Save the source to reload the preview. See the [zdevtools guide](https://cexer.github.io/zionjs/zdevtools.html) or the [offline manual](docs/zdevtools.md).

![The gallery search box in zdevtools with its XML, measured width and console result](docs/images/zdevtools-en_US.png)

Open `bin/tests/debug/debug.xml` in `bin/zdevtools.exe` and choose **Sources**. Click line 4 of `debug.js`, then click **External JS** in the sample. The yellow line is about to run. The tip shows `value` at 40. Press **F10** to see it change to 42. Expand `item` in **Locals** to inspect fields and methods, or use the pencil in the tip to edit a value.

![Paused at debug.js line 4 with value at 40 and item.details expanded in Locals](docs/images/sources-en_US.png)

## Core mechanisms and guides

Read in this order when learning the system, or jump directly to the layer you are changing:

- **[1. Minimal demo](https://cexer.github.io/zionjs/index.html):** four files build the counter with XML, a `#{message}` template, a `js-add`/`native-count` page script and a C host.
- **[2. Concepts & architecture](https://cexer.github.io/zionjs/concepts.html):** layers, the complete path of a click, lifecycle, ownership, threading and trust explained through the counter.
- **[Authoring component templates](https://cexer.github.io/zionjs/templates.html):** keep extending the counter with `#{message}`, optional attributes/elements, per-instance state and dynamic attribute bindings; the complete syntax is in the [Template syntax reference](https://cexer.github.io/zionjs/template-syntax.html).
- **[Integrating components in business code](https://cexer.github.io/zionjs/components.html):** template vs component type vs instance, how business code echoes per-instance state and dynamic bindings, public APIs, shared vs instance state, DOM/component/host events and lifecycle cleanup.
- **[C host integration and testing](https://cexer.github.io/zionjs/bridge.html):** counter-based C window, `js-add` synchronous requests, `native-count` queued events, multiple windows, logging and a test checklist.
- **[Themes & adaptation](https://cexer.github.io/zionjs/themes.html) · [Languages & localization](https://cexer.github.io/zionjs/locale.html) · [Build, test & deploy](https://cexer.github.io/zionjs/release.html):** style cascade, translation tables, building, packaging and publishing.

Quick previews of the two most common loops:

- **Page → host → page:** `ZionJS.call("js-add", {})` runs `onWebCall` synchronously; the host returns JSON and may push a later result with `zionjsPostToWeb(window, "native-count", json)`, received by `ZionJS.on("native-count", fn)`. See the working example in [Get started](https://cexer.github.io/zionjs/index.html).
- **Component → page:** `ZUI.notify(node, "counted", value)` is a bubbling DOM event; `ZUI.on/emit` is a document-level module hook. Use the narrowest channel; leave host calls for C commands and queries.

## Complete API reference

- **[C API reference](https://cexer.github.io/zionjs/api.html)** — all 24 exported functions (window lifetime, events/diagnostics, template/cache parsing, host handles, languages, memory), every struct/callback field, `ZionJSLogLevel` constants, ABI/thread/error rules and ownership tables. Signatures are extracted from [zionjs.h](include/zionjs.h) and checked against the DLL exports.
- **[JavaScript API reference](https://cexer.github.io/zionjs/javascript.html)** — complete runtime lifecycle, `ZionJS` bridge, `window` controller, `ZI18N`/`ZT`, `ZUI` framework, shared component members, instance methods, tab/message-box controllers and jQuery plugins, with a runnable sample per entry.
- **[Component reference](https://cexer.github.io/zionjs/window.html)** — every control, layout, dialog and framework part in the site sidebar: XML parameters with defaults, events/callbacks, usage example, actual `.zut` template/CSS/JS source, and links to the owning instance API.

For build steps and tests, see [Build, test & deploy](https://cexer.github.io/zionjs/release.html). `build.bat r` builds the x64 Release DLL; `python -B tests/smoke.py` runs WKE smoke tests; `python -B site/build.py`, `python -B site/check.py` and `python -B site/check_examples.py` build and validate this manual and every copyable example; `python -B tools/package.py` produces a relocated SDK check. Smoke testing and packaging launch desktop windows, even with `--smoke`: for unattended work use a dedicated test session away from the active desktop. Check `zionjsGetLastError()` on failure; sample logs append to `bin/log/tests-YYYY-MM-DD.log`.

## Languages and deployment

Load [language tables](bin/tests/en_US.xml) with `zionjsLoadTranslateTable`, then select one with `zionjsSetTranslateLanuage` (current ABI spelling). `zionjsGetOSLanguage()` returns the Windows display language; demos choose `zh_CN` for Chinese and `en_US` otherwise. Bind `label="hello.greet"` in XML; use `ZI18N.get(key, fallback)` for a live host lookup, `ZI18N.text(key)`/`ZT(key)` for the cached lookup and `ZionJS.on("languageChanged", fn)` to refresh derived text. In a product, ship your EXE next to the six runtime DLLs, `bin/zionjs/`, your `app/` directory and license notices; keep generated HTML, logs and personal settings out of the package.

For a complete host adapter, see [ZTrayIt](https://github.com/cexer/ztrayit) and its [host adapter](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp) and [window declaration](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml).

## Trust, licensing and repository

Use trusted local files and ES5. WKE is embedded in the host process and legacy; it cannot isolate untrusted web pages, and a renderer crash can end the process. XML, ZUT, CSS, JS and images are all trusted input.

Original code uses [0BSD](LICENSE). Review [third-party notices](licenses/), [WKE notices](licenses/wke/NOTICE.txt) and Microsoft runtime terms before distributing; SwinX is disabled on the Windows build. Contributor build notes and skills live in [AGENTS.md](AGENTS.md). The manual sources are in `site/` and generated pages are in the `build/pages` `gh-pages` worktree.
