---
name: zionjs-template
description: Author or review ZionJS ZUT templates, window XML, component JavaScript, bindings, layouts and themes. Use for control naming, markup formatting, interaction ownership and WKE rendering issues.
---

# Author a ZionJS component

Start at the repository root. Identify the XML caller, template, emitted HTML and code consuming the resulting nodes. Read [style and syntax conventions](references/style.md) before writing markup. It covers whitespace, naming, scoped tags, Lua blocks and runtime bindings.

## Choose the owner

- Application XML declares instances and passes parameters. ZionJS invokes the matching template with those parameters. Lua produces HTML, WKE creates the DOM and component scripts initialize behavior. A static component can stop at markup.
- Put built-ins in `bin/zionjs/components/<name>/<name>.zut`. Put application components under `components/` beside the entry XML. Edit source files, never generated HTML caches. Load trusted content only.
- Keep parsing, generic UI operations and layout primitives in `compiler.lua`, `ui.js` and `layout.js`. Implement control-specific logic in the corresponding ZUT or its companion JS. Compose existing components in templates. Declare child aliases in the parent. Avoid hard-coded control names in the compiler and handwritten control trees in application JS.
- Use [window.zut](../../../bin/zionjs/components/window/window.zut) for private templates and composition, [editbox.zut](../../../bin/zionjs/components/editbox/editbox.zut) for the shared editing menu, and [gridbox.zut](../../../bin/zionjs/components/gridbox/gridbox.zut) for row fragments. Declare named defaults directly under `<zui>` with unique IDs.
- Keep document rules in ui.css and shared theme rules in themes/. Declare external CSS in ZUT with style for and src. Add a theme attribute only for explicit overrides. Paths resolve relative to the ZUT. Use components/layout/ for layout components and components/splitter/ for both dividers. Shared root.zut, attributes.zut and rows.js live in components/. Use component classes, never application selectors or unscoped element rules.

## Implement the behavior

1. Follow the [background testing rules](../zionjs-test/SKILL.md). In an isolated interactive session, try the [two-counter example](assets/app.xml). Drag that file onto an open `bin/tests.exe` window with `app.js` and `components/` beside it. Click A, B, A. The status should read `a = 4 / 3`. A is 4, B is 11 and the shared click count is 3.
2. Register `ZUI.component(name, definition)` before mounting. `mount(dom)` returns the public API. Optional `update(dom, changes)` and `unmount(dom)` share the same private `this` as mount. Keep listeners, drag state, timers and values in the instance. Release them on unmount.
3. After registration put shared helpers and state under the component name. Compare `ZUI.gridbox.cancelDrag()` with `$gridbox("#files").widths()`. `ZUI.install(fn)` invokes fn immediately with the document's ZUI. Loading a module and mounting an instance have different lifetimes.
4. `$gridbox("#files")` and `$("#files").gridbox` return the same mounted instance. The latter is a property. Access its jQuery root via `.dom` and native element via `.dom[0]`. Require one matching root. Keep window operations on `window`, for example `window.ontop(true)`.
5. Use `ZUI.notify(dom, type, detail)` for bubbling events. Read `event.originalEvent.detail` in jQuery. Use `ZUI.on` and `ZUI.emit` between modules. `ZUI.templates(selector)` filters the stored direct children of the template container. `ZUI.clone(owner, "row")` deep-copies and translates an owner's named fragment. Mount new subtrees and release them before removal. Retain hidden tab instances and wait for a lazy page to mount before querying it.
6. For built-ins, review `bin/tests/gallary.xml`, the sample scripts, both dictionaries and the component inventory. Add focused tests for instance isolation, unmount/remount and actual user events. Follow the [test skill](../zionjs-test/SKILL.md) and [website skill](../zionjs-website/SKILL.md) for affected examples and public contracts.
