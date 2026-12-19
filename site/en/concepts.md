ZionJS is a single-process desktop UI runtime for trusted local content. It does not try to be a general-purpose browser or an application framework. Its job is narrow: turn declarative XML and small component templates into one HTML document, render it in an embedded WKE/WebKit view, and provide a small, explicit bridge between that document and your C host.

## The five mental models

Keep these five ideas in mind; every guide in this manual is a deeper view of one of them.

| Model | Question it answers | Main API or file |
| --- | --- | --- |
| **Host owns the application** | Where do business data, commands and the message loop live? | `zionjs.h`, `ZionJSWindowOptions` |
| **XML declares structure** | What controls exist in this window and how are they configured? | `app.xml`, [Component reference](window.html) |
| **ZUT compiles views** | How does a component tag become HTML? | `.zut` templates, [Template authoring](templates.html) |
| **Page runtime gives behavior** | How do controls keep state, react to users and exchange data? | `ZUI`, `ZionJS`, `ZI18N`, [JavaScript API](javascript.html) |
| **Theme and language are data** | How do one document and one set of markup change appearance and text? | CSS files, translation XML, [Themes](themes.html), [Languages](locale.html) |

## Architecture at a glance

| Layer | Responsibilities | Owns | Does not own |
| --- | --- | --- | --- |
| **C host** | Create windows, pump messages, answer `ZionJS.call`, post events, decide application state | Business objects, process lifetime, user configuration | HTML generation, component internals |
| **ZionJS C runtime** (`zionjs.dll`) | One STA UI thread, window lifecycle, WKE embedding and input, LuaJIT template compiler, HTML cache, language service, event queue | Windows and views, compiled templates, bridge transport | Your data model, application policy |
| **Page runtime** (`bin/zionjs/*.js`) | `ZionJS.ready/call/on/log`, `window` helpers, `ZUI` mounting/layout/theme/i18n, bundled jQuery | Document DOM, component instances, per-document state | Window creation, native message loop |
| **Views and components** | XML structure, `.zut` templates, component scripts, CSS themes, translations | Control behavior and presentation | Native window lifetime |

The process is one executable, one STA UI thread and one or more windows. All windows share the UI thread; each window has its own WKE view, document and JavaScript global environment. `ZUI` and component registrations are per document, so opening a second window gives it a fresh runtime; the native `JSRuntime` manages shared resources and the message loop.

## Lifecycle: from entry file to ready page

1. **Create.** `zionjsCreateWindow` validates options, resolves the entry XML relative to `zionjs.dll` (or accepts an absolute path in `preview` mode), and starts loading. A handle is returned immediately; the page is not ready yet.
2. **Compile.** The document loader reads XML, resolves component templates from the framework directory and the adjacent `components/` directory, runs the LuaJIT template engine and writes or reuses the HTML cache. Template expansion is pure compilation: no JavaScript runs and no WKE view exists yet.
3. **Render.** The host calls `zionjsShowWindow` or `zionjsRunWindow`. WKE loads the generated HTML/CSS/JS. `DOMContentLoaded` installs the language tables, runs queued `ZionJS.ready` callbacks, mounts controls in document order and performs the first layout.
4. **Interact.** User events run in the page. Components call `ZionJS.call(name, args)` for synchronous host commands and post DOM or page events for local listeners. The host answers synchronously and may use `zionjsPostToWeb` to queue an asynchronous event back to `ZionJS.on`.
5. **Release.** Closing a window through the host destroys the WKE view and HWND, releases the document's Lua state and COM objects. In an explicit shared loop, `zionjsDestroyWindow` marks cleanup to run after dispatch unwinds; `zionjsQuitLoop` can stop the loop from any thread while live windows remain valid.

Read [Host C integration](bridge.html) for the concrete calls and [C API reference](api.html) for every signature.

## Data flow between host and page

| Direction | Mechanism | Timing and semantics | Use it for |
| --- | --- | --- | --- |
| Page → host | `ZionJS.call(name, args)` → `onWebCall(window, method, args_json, opaque)` | Synchronous. Return UTF-8 JSON or `NULL` for unhandled methods. The returned string is borrowed and must stay valid until the next call. | Queries and commands that need an immediate answer (validation, save, current selection). |
| Host → page | `zionjsPostToWeb(window, event, json)` → `ZionJS.on(event, fn)` | Asynchronous queue; returns 1 when queued, not delivered. Strings are copied. | Results, notifications, progress, restore/show requests. |
| Component → local page | `ZUI.notify(node, type, detail)` (bubbling DOM event) or `ZUI.emit(name, ...args)` (document-level framework hooks) | Synchronous inside the document; no host round trip. | Wiring a reusable component to its owning page or sibling modules. |
| C host diagnostics | `ZionJSLogOptions` + `zionjsSetLogOptions`, `window.onConsole` | Process-wide log sink runs synchronously on the emitting thread; console callback is per window. | Debugging and failure reporting. |

Keep callbacks short: the page waits synchronously during `ZionJS.call`. For long work, return promptly, run the work off the calling path and post results from the owning UI thread after checking that the window is still alive.

## Ownership and threading rules

- **One STA UI thread** creates and operates windows, WKE views and native controls. `zionjsQuitLoop`, `zionjsAlloc` and `zionjsFree` are callable from any thread.
- **UTF-8 everywhere.** Strings passed in or returned are UTF-8; the host must copy strings it keeps beyond their documented lifetime.
- **Borrowed results.** `zionjsPostToWeb` copies its inputs. `onWebCall`'s return value, host-window/WebView/Lua handles, `zionjsGetLastError`, cache state strings and parse results are borrowed; copy before the next call or window close.
- **Memory.** `zionjsAlloc` memory is owned by the caller and freed exactly once with `zionjsFree`; never free borrowed results, handles or memory from another allocator. No cross-CRT `free`.
- **Trusted local content only.** WKE is embedded in-process and legacy; it cannot sandbox untrusted pages. Scripts have the same trust level as the application. XML, ZUT, CSS, JS and images must all be trusted local files.

## Components, templates and themes are separate concerns

- A **template** (`.zut`) is a compile-time rule that transforms one component tag plus its attributes and children into HTML. Templates can include Lua, fragments, other components and dynamic binding attributes. See [Template authoring](templates.html).
- A **component** adds behavior. `ZUI.component(name, definition)` registers one `mount(dom)` (and optional `update`/`unmount`) implementation. Each mounted root gets a private instance context and public API object; the component name also holds shared module state and functions for the document. See [Components & business integration](components.html).
- **Business consumption** is just the page and host around them: `ZionJS.ready` wires DOM/component events, `ZionJS.call` talks to C, `ZionJS.on` receives queued host events, and `ZionJS.log` reports diagnostics. Component authors expose a small API; consumers use instance accessors (`$counter("#a")`) or DOM/jQuery events; the host stays in C.
- A **theme** changes colors, typography and control skins through CSS: shared theme files in `bin/zionjs/themes/` plus per-component base and theme-specific styles declared beside the ZUT. Templates do not switch on the theme name; CSS cascade and `body.<theme>` classes do. See [Themes & adaptation](themes.html).
- **Language tables** are data keyed by stable strings. XML labels can name keys; `ZI18N` and `ZUI.translate` apply them, and `ZionJS.on("languageChanged")` lets dynamic text refresh. See [Languages & localization](locale.html).
- **Dynamic bindings** are deferred decisions: `eval:` runs a cached JavaScript expression with `data` and root `this`, `attr:` reads a root HTML attribute, and `call:` invokes a named function with a private embedded scope. Components resolve them with `ZUI.resolve`. See [Dynamic attributes & bindings](bindings.html).

## Reading paths

- **New to ZionJS:** this page → [Get started](index.html) → [Template authoring](templates.html) → [Components & business integration](components.html) → [Host C integration](bridge.html).
- **Building UI:** [Template authoring](templates.html) → [Dynamic attributes & bindings](bindings.html) → [Themes & adaptation](themes.html) → [Component reference](window.html).
- **Writing a host or shipping:** [Host C integration](bridge.html) → [C API reference](api.html) → [Build, test & deploy](release.html).
- **Looking up exact signatures:** [JavaScript & component API](javascript.html) and [C API reference](api.html) are generated from the runtime tables and `zionjs.h`; component pages list parameters, events, examples and the actual template source.

Continue with [Get started](index.html) for the smallest runnable example, or jump to the layer you are working on from the sidebar.
