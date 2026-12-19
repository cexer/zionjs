# ZionJS

[简体中文](README.zh_CN.md) · [Documentation](https://cexer.github.io/zionjs/) · [Counter example](examples/counter/)

ZionJS builds a Windows x64 desktop UI from one C host, one XML view and small LuaJIT component templates. The host owns the window, the message loop and your business data; ZionJS compiles the view to HTML, renders it with embedded WKE/WebKit and carries JSON between the page and C.

[Download the x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [Documentation](https://cexer.github.io/zionjs/) · [C API reference](https://cexer.github.io/zionjs/api.html) · [JavaScript & component API](https://cexer.github.io/zionjs/javascript.html)

## How the framework fits together

| Layer | You write | ZionJS provides |
| --- | --- | --- |
| C host | Entry point, callbacks, state, message loop | Window lifetime, one STA loop, C ABI, JSON bridge |
| XML view | `app.xml` with controls, layout and data bindings | Parser, component resolution, HTML cache |
| Templates and components | `.zut` templates, component scripts, public APIs | LuaJIT compiler, mounting, instance accessors, events |
| Page runtime | `ZionJS.ready` wiring and UI rules | `ZionJS`, `ZUI`, `ZI18N`, bundled jQuery, layout |
| Appearance and language | CSS styles/themes and translation tables | Cascade, per-component theme overrides, runtime switching |
| Distribution | Build, package and host adapter code | SDK layout, diagnostics, cache keys |

Concept first: [Concepts & architecture](https://cexer.github.io/zionjs/concepts.html) explains the layers, the full load-to-close lifecycle, data flow, ownership and the trusted-local-content boundary. Every guide below moves from a concrete instance to its rules before listing edge cases.

## Quick start

1. Clone the repository and run the checked-in Release binaries. `bin\tests.exe` opens the component gallery; `bin\tests.exe hello.xml` opens a minimal XML window; drag any trusted local XML file onto a `tests.exe` window to preview it in memory.
2. Build the counter sample in an **x64 Native Tools Command Prompt for VS 2022** at the repository root: run `examples\counter\build.cmd`, then `build\counter\counter.exe`. The zip contains `include/` and `lib/`; for your own project copy the six runtime DLLs and the complete `bin/zionjs/` tree next to your EXE and put your XML and JS in `app/`. Entry paths are relative to `zionjs.dll`.
3. Read the host guide, then run [Host C integration](https://cexer.github.io/zionjs/bridge.html) and [C API reference](https://cexer.github.io/zionjs/api.html) beside your first window.

The gallery XML supports **Win98** (default), **Windows XP (Luna Blue)** and **Modern**: set `theme="winxp"`/`theme="modern"` on `window` or call `ZUI.theme("winxp")` at runtime. Component base styles and theme overrides live beside each `.zut`; shared theme files live under `bin/zionjs/themes/`.

| Win98 | Windows XP · Luna | Modern |
| --- | --- | --- |
| [![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/win98-gallery.png) | [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/winxp-gallery.png) | [![ZionJS · Modern](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/en_US/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=en_US
bin\tests.exe gallary.xml --lang=en_US --alternate
```

The compact [gallary.xml](bin/tests/gallary.xml) and [counter example](examples/counter/) are in the repository. Each component has its own tab in the gallery; the shared event log keeps the latest 200 entries. Run `bin\tests.exe overview.xml` for the compact overview used in the component reference.

## Core mechanisms and guides

Read in this order when learning the system, or jump directly to the layer you are changing:

| Topic | Guide | What it answers |
| --- | --- | --- |
| Framework model | [Concepts & architecture](https://cexer.github.io/zionjs/concepts.html) | Layer responsibilities, window/page lifecycle, host bridge, ownership, threading and trust boundaries |
| Template authoring | [Template authoring](https://cexer.github.io/zionjs/templates.html) · [Dynamic attributes & bindings](https://cexer.github.io/zionjs/bindings.html) | From one `.zut` template to Lua expressions, fragments, native overrides, `@{attributes}`, `@{root}` and runtime `eval:`/`attr:`/`call:` decisions |
| Components & business integration | [Components & business integration](https://cexer.github.io/zionjs/components.html) | Template vs component type vs instance, counters and public APIs, shared vs instance state, DOM/component/host events, lifecycle cleanup, consuming components from page and C host |
| Appearance | [Themes & adaptation](https://cexer.github.io/zionjs/themes.html) | Three-layer style model, resource declarations, custom theme walkthrough, runtime `ZUI.theme` switching and WKE verification |
| Language | [Languages & localization](https://cexer.github.io/zionjs/locale.html) | Translation tables, lookup fallback chain, XML labels, `ZI18N`/`ZT`, live language changes |
| Host bridge | [Host C integration](https://cexer.github.io/zionjs/bridge.html) | Minimal C window, synchronous requests, queued events, multiple windows, diagnostics and shutdown |
| Build and ship | [Build, test & deploy](https://cexer.github.io/zionjs/release.html) | Build, static/WKE tests, SDK packaging, runtime layout and website publishing |

Quick previews of the two most common loops:

- **Page → host → page:** `ZionJS.call("increment", {})` runs `onWebCall` synchronously; the host returns JSON and may push a later result with `zionjsPostToWeb(window, "count", json)`, received by `ZionJS.on("count", fn)`. See the working example in [Get started](https://cexer.github.io/zionjs/index.html).
- **Component → page:** `ZUI.notify(node, "counted", value)` is a bubbling DOM event; `ZUI.on/emit` is a document-level module hook. Use the narrowest channel; leave host calls for C commands and queries.

## Complete API reference

- **[C API reference](https://cexer.github.io/zionjs/api.html)** — all 24 exported functions (window lifetime, events/diagnostics, template/cache parsing, host handles, languages, memory), every struct/callback field, `ZionJSLogLevel` constants, ABI/thread/error rules and ownership tables. Signatures are extracted from [zionjs.h](include/zionjs.h) and checked against the DLL exports.
- **[JavaScript & component API](https://cexer.github.io/zionjs/javascript.html)** — complete runtime lifecycle, `ZionJS` bridge, `window` controller, `ZI18N`/`ZT`, `ZUI` framework, shared component members, instance methods, tab/message-box controllers and jQuery plugins, with a runnable sample per entry.
- **[Component reference](https://cexer.github.io/zionjs/window.html)** — every control, layout, dialog and framework part in the site sidebar: XML parameters with defaults, events/callbacks, usage example, actual `.zut` template/CSS/JS source, and links to the owning instance API.

For build steps and tests, see [Build, test & deploy](https://cexer.github.io/zionjs/release.html). `build.bat r` builds the x64 Release DLL; `python -B tests/smoke.py` runs WKE smoke tests; `python -B site/build.py`, `python -B site/check.py` and `python -B site/check_examples.py` build and validate this manual and every copyable example; `python -B tools/package.py` produces a relocated SDK check. Smoke testing and packaging launch desktop windows, even with `--smoke`: for unattended work use a dedicated test session away from the active desktop. Check `zionjsGetLastError()` on failure; sample logs append to `bin/log/tests-YYYY-MM-DD.log`.

## Languages and deployment

Load [language tables](bin/tests/en_US.xml) with `zionjsLoadTranslateTable`, then select one with `zionjsSetTranslateLanuage` (current ABI spelling). `zionjsGetOSLanguage()` returns the Windows display language; demos choose `zh_CN` for Chinese and `en_US` otherwise. Bind `label="hello.greet"` in XML; use `ZI18N.get(key, fallback)` for a live host lookup, `ZI18N.text(key)`/`ZT(key)` for the cached lookup and `ZionJS.on("languageChanged", fn)` to refresh derived text. In a product, ship your EXE next to the six runtime DLLs, `bin/zionjs/`, your `app/` directory and license notices; keep generated HTML, logs and personal settings out of the package.

For a complete host adapter, see [ZTrayIt](https://github.com/cexer/ztrayit) and its [host adapter](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp) and [window declaration](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml).

## Trust, licensing and repository

Use trusted local files and ES5. WKE is embedded in the host process and legacy; it cannot isolate untrusted web pages, and a renderer crash can end the process. XML, ZUT, CSS, JS and images are all trusted input.

Original code uses [0BSD](LICENSE). Review [third-party notices](licenses/), [WKE notices](licenses/wke/NOTICE.txt) and Microsoft runtime terms before distributing; SwinX is disabled on the Windows build. Contributor build notes and skills live in [AGENTS.md](AGENTS.md). The manual sources are in `site/` and generated pages are in the `build/pages` `gh-pages` worktree.
