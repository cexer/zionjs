A component combines a structure, a behavior and a public API. The ZUT template describes the HTML. JavaScript handles interaction. Window XML places each instance and supplies its parameters. A component that only displays fixed content can stop at the template.

## Concept: three layers, two lifetimes

Before the example, separate the three things that look like "the component":

| Layer | Declared in | Lifetime | You write | Consumers see |
| --- | --- | --- | --- | --- |
| **Template** | `.zut` `<template>` | Compile-time rule; compiled once per document | HTML structure, Lua expressions, `@{attributes}`, `@{root}` | The rendered DOM element |
| **Component type** | `.zut` script + `ZUI.component(name, definition)` | One registration per document | `mount`, optional `update` and `unmount`; shared functions under `ZUI.<name>` | The public API returned by `mount` |
| **Instance** | An XML tag such as `<counter id="a">` | Created when mounted, released on unmount | Instance state and private helpers in the mount closure | `$counter("#a")` / `$("#a").counter`, `.dom`, notifying DOM events |

Two lifetimes matter when wiring business code: **module scope** (`ZUI.install` callback and `ZUI.<name>`) lives for the document and is shared by all instances; **instance scope** (`mount` closure and the returned API) lives until `ZUI.unmount`. The page (`app.js`) is the consumer bridge between those objects, the DOM and the C host.

The complete guide moves from one instance to the framework, then back to business consumption: build the two-button example, inspect the runtime helpers, then read section 6 for how `ZionJS.ready`, events, `ZionJS.call`, lifecycle cleanup and error handling fit together.

## Quick tour: what the caller sees

Build two counting buttons. A starts at 2 and B starts at 10. Clicking A once displays A 3 on the button and `a = 3` in the status line. B still reads 10. The button owns the count and its display. The application listens for `counted`.

- `$("#a")` returns a jQuery selection for events and styling.
- `$counter("#a")` and `$("#a").counter` return the same public instance. Read the property without parentheses.
- `$counter("#a").value()` reads A. `$("#b").counter.reset()` resets only B.
- `$counter("#a").dom` returns the root as a jQuery object. Use `.dom[0]` for the native element.

## 1. Define the structure

Create an `app` directory beside the executable. Save the following file as `app/components/counter/counter.zut`. Use UTF-8 throughout.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="counter.js"/>

  <template name="counter">
    <button type="button" @{root} @{attributes} start="#{start or '0'}">
      {{ children() }}
      &nbsp;<strong></strong>
    </button>
  </template>
</zui>
```

ZionJS passes the attributes of the XML tag to the template. Lua renders a native button. `@{root}` identifies the element to mount. `@{attributes}` forwards common attributes such as id and height. The template emits start explicitly, inserts the caption with `children()` and leaves a strong element for the number. When the ID and the component root belong to different elements, select the root to get the instance.

`for="counter"` includes this script when the page uses the template. `src` gives the source path relative to the declaring ZUT. Both buttons share the same script. Inline scripts also execute as written and register behavior explicitly with `ZUI.component`. Write inline ZUT scripts as raw JavaScript. See [ZUT body rules](templates.html). Application scripts declared in the window run after the initial mount.

## 2. Give each button its own count

Save this as `app/components/counter/counter.js`. Read it from the outside in. First find the module setup in `install`, then the instance setup in `mount`, then the public methods it returns.

```js
ZUI.install(function () {
    "use strict";

    function number(value) {
        var n = Number(value);
        return isFinite(n) ? n : 0;
    }

    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $output = $button.children("strong");
            var count = number($button.attr("start"));

            function set(next) {
                count = number(next);
                $output.text(count);
            }

            function increment() {
                ZUI.counter.clicks++;
                set(count + 1);
                ZUI.notify(dom, "counted", count);
            }

            set(count);
            $button.on("click.counter", increment);
            this.set = set;
            this.dispose = function () {
                $button.off("click.counter", increment);
            };

            return {
                value: function () { return count; },
                reset: function () { set(0); }
            };
        },

        update: function (dom, changes) {
            if (changes.start !== undefined) this.set(changes.start);
        },

        unmount: function (dom) {
            this.dispose();
        }
    });

    ZUI.counter.clicks = 0;
    ZUI.counter.format = function (n) {
        return "[" + n + "]";
    };
});
```

The page defines `number` once. Each mount creates a separate `count` and click handler. All three lifecycle methods share a private `this` for that instance, so `update` can call `this.set`. The application sees `value`, `reset` and the read-only `dom` property supplied by the framework. In a regular jQuery event handler, `this` points to the DOM element.

## 3. Declare two instances

Save this as `app/app.xml`. The tag chooses the template. The IDs distinguish instances. Keeping the application script in the window lets other applications reuse the counter.

```xml
<window title="Counters" buttons="close" size="480x320">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="a" height="32" start="2">A</counter>
    <counter id="b" height="32" start="10">B</counter>
    <static id="status">Ready</static>
  </vlayout>
</window>
```

Save this as `app/app.js`. The component sends a bubbling DOM event with `ZUI.notify`. jQuery exposes the original event as `event.originalEvent`. Read the number from the event to keep the handler independent of the caption.

```js
ZionJS.ready(function () {
    $("#a, #b").on("counted.app", function (event) {
        var value = event.originalEvent.detail;
        $("#status").text(this.id + " = " + value);
    });
});
```

Drop `app.xml` onto an open `tests.exe` window or use `app/app.xml` as the [C host entry](bridge.html). Click each button. To try the following snippets, insert them at the end of the ready callback above, one at a time.

```js
var a = $counter("#a");
var b = $("#b").counter;
a.dom.trigger("click");
ZionJS.log([a.value(), b.value(), $("#status").text()].join(" / "));
```

On a fresh launch the log should read `3 / 10 / a = 3`. Both accessors require exactly one mounted root. `$counter` also accepts a DOM node or a single-element jQuery object. An empty selection, multiple matches, a different component type or a pending mount raises an error. Wait for a deferred panel to be prepared before querying its controls.

## 4. ZUI and the page runtime

Each document loads `ui.js`. The script keeps component definitions, subscriptions, template nodes and cached expressions in its closure. Applications and components use the same `ZUI` API. Try the snippets individually at the end of the counter example’s ready callback on a fresh page.

### What does install pass to the callback?

```js
ZUI.install(function (ui) {
    ZionJS.log(String(ui === ZUI));
});
```

Expected log: `true`. install invokes its callback immediately. New windows and reloads get a fresh ZUI. The native ZionJSRuntime manages windows and the message loop.

### Where should state live?

```js
$counter("#a").reset();
ZionJS.log($("#a").counter.value() + " / " + $("#b").counter.value());
```

Expected log: `0 / 10`. Only A resets. Keep shared helpers in the install closure. Each mount creates a separate count. Lifecycle hooks share private state through the instance context.

### Notify the application

```js
ZUI.install(function () {
    var button = $counter("#a");
    ZUI.notify(button.dom[0], "counted", 7);
    ZionJS.log($("#status").text());
});
```

Expected log: `a = 7`. The button still reads 2. notify sends a bubbling event with the given node, name and payload. The application reads 7 from event.originalEvent.detail.

### Send notifications between modules

```js
ZUI.install(function () {
    ZUI.on("demo:format", function (unit) {
        ZionJS.log(unit);
    });
});
ZUI.install(function () {
    ZUI.emit("demo:format", "px");
});
```

Expected log: `px`. Subscribe first, then emit. The notification stays inside this document without using the DOM. Subscribe in install to avoid adding a listener on every mount.

### Which data and functions belong to the component type?

Registering `ZUI.component("counter", ...)` creates `ZUI.counter` for this document. Define clicks and format once after registration. A click changes the selected button’s value and increments the shared click count.

```js
var a = $counter("#a");
var b = $("#b").counter;
a.dom.trigger("click");
ZionJS.log([
    ZUI.counter.format(a.value()),
    ZUI.counter.format(b.value()),
    ZUI.counter.clicks
].join(" / "));
```

The log reads `[3] / [10] / 1`. Only A changed. Both instances use the same formatter and click total. Unmounting a single instance leaves shared data intact.

For example, `ZUI.gridbox.dragOwner` is the root of the grid currently being resized, or null when idle. `ZUI.gridbox.cancelDrag()` cancels that drag. Read one grid’s widths with `$gridbox("#files").widths()`. Declare dependencies before accessing their component objects.

### Get the native element

```js
var button = $counter("#a");
ZionJS.log(String(button.dom[0] === $("#a")[0]));
```

Expected log: `true`. Use .dom for jQuery methods and .dom[0] for the native root.

### Find a stored template node

```js
var box = ZUI.templates("#zui-okcancelbox");
ZionJS.log(String(box.length === 1 && box.is("[role=dialog]")));
```

Expected log: `true`. The framework detaches the hidden template container and retains its original direct children. templates filters them into a new jQuery collection without cloning nodes. Use `ZUI.templates("[pages]")` to find panel groups. Use `$counter("#a")` for a live counter.

### Mount and release a clone

```js
ZUI.install(function () {
    var copy = $("#a").clone().attr("id", "copy");
    copy.insertAfter("#a");
    ZUI.mount(copy[0]);
    copy.counter.reset();
    ZionJS.log(String(copy.counter.value()));
    ZUI.unmount(copy);
    copy.remove();
});
```

Expected log: `0`. ZUI.mount extracts fragments and mounts the new nodes. Call ZUI.unmount before removing them.

### Request a layout pass

```js
$("#status").text("Ready");
ZUI.layout();
ZionJS.log(String($("#a, #b").length));
```

Expected log: `2`. Both counters are present. Call `ZUI.layout()` after changing content. The layout module handles hidden panels internally.

### Copy a component fragment with ZUI.clone

Store a fragment named badge in a detached container. Each call to `ZUI.clone` creates a new node.

```js
ZUI.install(function () {
    var box = $('<div><span fragment="badge"></span></div>');
    var root = box[0];
    ZUI.mount(root);

    $(ZUI.clone(root, "badge")).text("A").appendTo(box);
    $(ZUI.clone(root, "badge")).text("B").appendTo(box);
    ZUI.mount(root);

    ZionJS.log(box.children().first().text() + " / " +
               box.children().last().text());
    ZUI.unmount(root);
    box.empty();
});
```

The log reads `A / B`. `mount` extracts the fragment. ZUI.mount initializes controls in the copies. Release instances before clearing the container with jQuery.

The second argument to `ZUI.clone(owner, fragment)` names the fragment. Missing, blank or unknown names throw. Use jQuery’s `box.clone()` to copy the entire container.

## 5. Update, release and remount

`ZUI.update` explicitly invokes the optional update hook. Editing an HTML attribute does not invoke it. Keep the instance when temporarily hiding a control. Before removing a subtree, call `ZUI.unmount` to release children before their parent. It leaves the DOM in place. The application owns its own event listeners.

```js
var root = $("#a");
ZUI.update(root, {start: 8});
ZUI.unmount(root);
ZUI.mount(root);
var fresh = root.counter;
fresh.dom.trigger("click");
```

The update sets A to 8. Remounting reads the original start value of 2, so the click produces 3. Fetch the new public object after remounting. Mounting an already active node again does not duplicate its listeners. Registration checks for name collisions with global functions and jQuery properties. Window operations use `window.ontop(true)` and other window methods directly.

## 6. Business integration: consuming components in a page and host

A component never owns business data or the native window. Consumption happens in three explicit places: the page script (`app.js`), the host C callback, and the component author's public surface.

### 6.1 The page script is the wiring layer

`ZionJS.ready(fn)` runs after the language table and page runtime are ready; register DOM and component listeners there, not at top level. Inside the callback, choose the narrowest channel that matches the need:

| Need | Use | Timing | Where it is documented |
| --- | --- | --- | --- |
| Component tells its page "something happened" | DOM event via `ZUI.notify(node, type, detail)` or a component-authored callback option | Immediate, same document | The example's `counted` event; [JavaScript API](javascript.html) |
| One page module notifies another | `ZUI.on(name, fn)` / `ZUI.emit(name, ...args)` | Immediate, document-level, no DOM | Section 4 above |
| Page asks the C host for data or an action | `ZionJS.call(method, argsObject)` | Synchronous; returns the host's parsed JSON | [Host C integration](bridge.html) and [C API reference](api.html) |
| C host pushes data or commands to the page | `zionjsPostToWeb(window, event, json)` → `ZionJS.on(event, fn)` | Asynchronous queue; one listener per event name per document | [Host C integration](bridge.html) |
| Report or diagnose a failure | `ZionJS.log(level, message)` and `console.*` (forwarded to the host log sink) | Synchronous into configured log callbacks | [C API reference](api.html) |

`ZionJS.on` replaces the previous handler for the same event name in that document; use one dispatcher per event name when multiple views need it, or use `ZUI.on/emit` inside the page. `ZionJS.call` blocks the page until the C callback returns, so keep callbacks short and return a JSON object or boolean string. When a host callback posts a follow-up event before returning, the event arrives after the synchronous call unwinds.

### 6.2 Ownership rules for state and cleanup

- **Instance state stays in the mount closure.** Counters, open popovers, drag state and timers belong to one mounted root; return only the operations or reads the business needs. Never store per-instance values in `ZUI.<name>`.
- **Shared helpers stay on the component type.** Formatting functions, caches or counters shared by all instances belong in the `ZUI.install` callback as `ZUI.<name>.<member>`. They live until the document closes.
- **The consumer owns its listeners.** Bound jQuery handlers should use a namespace (for example `.counter`) and be removed in `unmount`; page-level listeners on `#a` belong to the page. Before removing a subtree, call `ZUI.unmount(root)`; it calls each instance's `unmount` from child to parent without removing the DOM.
- **Programmatic changes use explicit hooks.** Editing a DOM attribute does not call `update`; call `ZUI.update(root, changes)` or a public method. When mounting an already active node, the framework does not duplicate listeners; when remounting after unmount, fetch the fresh `$component(...)` object.
- **Errors are observable.** A component throwing during mount, a binding failure, or an unhandled host call should be logged through the ordinary bridge (`ZionJS.log`/`console.error`); the runtime preserves `window.__zionjsError` and reports it to the host through the native error channel.

### 6.3 Complete API surfaces

- Component authors implement `mount(dom)`, optional `update(dom, changes)` and `unmount(dom)`; return a plain object as the public instance API. The framework adds a read-only `.dom` jQuery property. See [`ZUI.component`](javascript.html#ZUI.component), [`ZUI.update`](javascript.html#ZUI.update), [`ZUI.unmount`](javascript.html#ZUI.unmount) and [`ZUI.mount`](javascript.html#ZUI.mount).
- Consumers access one instance with `$name("#id")`, `$("#id").name` or `$name(dom)`; one selection must match exactly one mounted root. Instance methods and shared members for the built-in components are listed in the [JavaScript & component API reference](javascript.html); each component page in the [Component reference](window.html) lists its XML parameters, events, example and template source.
- Host applications answer `ZionJS.call` in `onWebCall` and push events with `zionjsPostToWeb`; every C declaration, buffer lifetime and thread rule is in the [C API reference](api.html) and the step-by-step [Host C integration](bridge.html) guide.

Continue with the [JavaScript reference](javascript.html), [dynamic conditions](bindings.html), [host integration](bridge.html) or [templates and XML](templates.html).
