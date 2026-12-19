**ZionJS is a small desktop UI runtime that runs inside your own program.** It is not a browser and not a full application framework. You describe windows in XML, turn tags into HTML with `.zut` templates, handle interaction with page scripts, and keep data in your C host; ZionJS compiles XML and templates into a document, renders it in the embedded WKE view and bridges calls between the page and C.

## Meet it through the counter

Recall the four files in the [minimal demo](index.html):

- `app.xml` declares what is in the window: a `<counter>` tag and a `<static id="total">` number.
- `counter.zut` says what HTML `<counter>` becomes: a button whose label comes from `#{message}`.
- `app.js` handles clicks in the page, asks the host to add one with `ZionJS.call("js-add", ...)` and receives the new number with `ZionJS.on("native-count", ...)`.
- `main.c` is the C host: it creates the window, owns the `count` variable, and after handling `js-add` sends the new value back with `zionjsPostToWeb`.

So a ZionJS application is always two sides working together: a page (XML, templates, CSS, JavaScript plus the bundled `ZUI`/`ZionJS` runtime) and a C host that owns windows and business data. ZionJS is the layer that connects them.

## One click through the layers

These layers are just the parts you already saw in the counter; there is no second set of concepts to memorize:

- **C host:** owns window lifetime, the message loop and business state. It calls `zionjsCreateWindow` and `zionjsRunWindow`, answers page requests in `onWebCall`, and posts results or notifications back with `zionjsPostToWeb`.
- **ZionJS runtime (`zionjs.dll`):** loads and compiles XML and `.zut` templates into HTML and caches it; it embeds WKE, runs the single UI thread and input events, holds language tables and delivers queued calls.
- **Templates and views:** XML chooses components and passes attributes and children; templates generate HTML at compile time with `#{...}`, `if`, `@{...}` and related syntax; CSS themes change only appearance and language tables change only text.
- **Page runtime:** each document gets `ZionJS`, `ZUI`, `ZI18N` and jQuery. `ZionJS.ready` runs when the page is ready; `ZUI` mounts components, lays out the page and translates text; component scripts keep each instance's own state in `mount`.
- **Business wiring:** stays between the page script and the C host. The page sends requests with `ZionJS.call` and receives events with `ZionJS.on`; the host decides how requests are handled and where state lives. Components only own their view, instance state and a small public interface.

## Where a click goes and comes back

Using `+1` in the counter:

1. The user clicks the button, so the ordinary DOM click handler in `app.js`, `$("#add").on("click", ...)`, runs.
2. The handler calls `ZionJS.call("js-add", {})`. This is a synchronous page → host request: the C runtime passes the method name and arguments to the host's `onWebCall`, and the page waits for the return value.
3. `receive` in `main.c` checks for `js-add`, increments `count`, calls `zionjsPostToWeb(window, "native-count", json)` to queue the new number for the page, and returns `"true"` immediately.
4. After the synchronous call returns, the queued `native-count` event reaches the page, invokes the `ZionJS.on("native-count", ...)` callback, and that callback writes the new number into `#total`.
5. If the page calls a method the host does not handle, `onWebCall` returns `NULL`, `ZionJS.call` returns a false value, and the page script can log the error.

From opening a window to closing it follows the same order:

1. `zionjsCreateWindow` reads and compiles the entry XML and `.zut` templates, writes or reuses the HTML cache, and returns a window handle.
2. The host calls `zionjsShowWindow` or `zionjsRunWindow`; WKE loads the generated HTML/CSS/JS, runs `ZionJS.ready` callbacks and mounts components.
3. User interaction runs in the page, exchanging commands and events with the host as above.
4. Closing a window destroys the WKE view and window first, then releases the document's Lua state; in shared-loop mode `zionjsDestroyWindow` performs the cleanup.

## Who owns what

- **Threading:** all windows are created and operated on one STA UI thread that also pumps the message loop; only `zionjsQuitLoop`, `zionjsAlloc` and `zionjsFree` may be called from other threads.
- **Data:** the C host owns business data, window closing policy and configuration; per-instance component state lives in each component's `mount` closure; pages hold only the current document's DOM and temporary state.
- **Strings and memory:** all text is UTF-8. Returned strings and handles are borrowed by default; copy them if you keep them. Memory from `zionjsAlloc` belongs to the caller and is freed once with `zionjsFree`; never free borrowed memory or cross CRT boundaries.
- **Errors and logs:** after a C failure read `zionjsGetLastError()` immediately; pages report with `ZionJS.log` or `console.*`, which the host receives via log options or `onConsole`.
- **Trust:** WKE runs inside the host process and cannot sandbox untrusted pages. Load only trusted local XML, ZUT, CSS, JavaScript and images.

## Continue reading

- Change the UI: [Authoring component templates](templates.html) → [Integrating components in business code](components.html)
- Connect and verify the C host: [C host integration and testing](bridge.html)
- Look up complete details: [Template syntax reference](template-syntax.html) · [JavaScript API reference](javascript.html) · [C API reference](api.html)
- Appearance, languages and publishing: [Themes & adaptation](themes.html) · [Languages & localization](locale.html) · [Build, test & deploy](release.html)
