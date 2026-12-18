A component combines a structure, a behavior and a public API. The ZUT template describes the HTML. JavaScript handles interaction. Window XML places each instance and supplies its parameters. A component that only displays fixed content can stop at the template.

## Start with the caller

Build two counting buttons. A starts at 2 and B starts at 10. Clicking A once displays A 3 on the button and `a = 3` in the status line. B still reads 10. The button owns the count and its display. The application listens for `counted`.

- `$("#a")` returns a jQuery selection for events and styling.
- `$counter("#a")` and `$("#a").counter` return the same public instance. Read the property without parentheses.
- `$counter("#a").value()` reads A. `$("#b").counter.reset()` resets only B.
- `$counter("#a").dom` returns the root as a jQuery object. Use `.dom[0]` for the native element.

## 1. Define the structure

Create an `app` directory beside the executable. Save the following file as `app/components/counter.zut`. Use UTF-8 throughout.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="components/counter.js"/>

  <template name="counter"><![CDATA[
    <button type="button" @{root} @{attributes} start="#{start or '0'}">
      {{ children() }} <strong></strong>
    </button>
  ]]></template>
</zui>
```

ZionJS passes the attributes of the XML tag to the template. Lua renders a native button. `@{root}` identifies the element to mount. `@{attributes}` forwards common attributes such as id and height. The template emits start explicitly, inserts the caption with `children()` and leaves a strong element for the number. When the ID and the component root belong to different elements, select the root to get the instance.

`for="counter"` includes this script when the page uses the template. `src` gives the source path relative to the window XML. Both buttons share the same script. Inline scripts also execute as written and register behavior explicitly with `ZUI.component`. Wrap inline code containing XML metacharacters in CDATA. Application scripts declared in the window run after the initial mount.

## 2. Give each button its own count

Save this as `app/components/counter.js`. Read it from the outside in. First find the module setup in `install`, then the instance setup in `mount`, then the public methods it returns.

```js
ZUI.install(function (runtime) {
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
                set(count + 1);
                runtime.notify(dom, "counted", count);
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

Save this as `app/app.js`. The component sends a bubbling DOM event with `runtime.notify`. jQuery exposes the original event as `event.originalEvent`. Read the number from the event to keep the handler independent of the caption.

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

## 4. Who owns runtime?

`runtime` is the JavaScript object shared by modules in a single document. Lua generates the HTML, component scripts register definitions, and `ZUI.mount(document)` initializes the first set of controls. Application scripts then run. Try each snippet separately inside the `ready` callback of the two-counter example, starting with a fresh page.

### How many runtimes does one page have?

```js
var first;
ZUI.install(function (runtime) {
    first = runtime;
});
ZUI.install(function (runtime) {
    ZionJS.log(String(first === runtime));
});
```

Expected log: `true`. Both callbacks run immediately with the same object. Opening a window or reloading creates a fresh runtime. The native ZionJSRuntime manages windows and the message loop.

### Where should state live?

```js
$counter("#a").reset();
ZionJS.log($("#a").counter.value() + " / " + $("#b").counter.value());
```

Expected log: `0 / 10`. Only A resets. Keep shared helpers in the install closure. Each mount creates a separate count. Lifecycle hooks share private state through the instance context.

### Notify the application

```js
ZUI.install(function (runtime) {
    var button = $counter("#a");
    runtime.notify(button.dom[0], "counted", 7);
    ZionJS.log($("#status").text());
});
```

Expected log: `a = 7`. The button still reads 2. notify sends a bubbling event with the given node, name and payload. The application reads 7 from event.originalEvent.detail.

### Send notifications between modules

```js
ZUI.install(function (runtime) {
    runtime.on("demo:format", function (unit) {
        ZionJS.log(unit);
    });
});
ZUI.install(function (runtime) {
    runtime.emit("demo:format", "px");
});
```

Expected log: `px`. Subscribe first, then emit. The notification stays inside this document without using the DOM. Subscribe in install to avoid adding a listener on every mount.

### Share a helper with provide and require

```js
ZUI.install(function (runtime) {
    runtime.provide("demo:formatCount", function (n) {
        return "[" + n + "]";
    });
});
ZUI.install(function (runtime) {
    var format = runtime.require("demo:formatCount");
    ZionJS.log(format($counter("#b").value()));
});
```

Expected log: `[10]`. Load the provider first. require looks up a module without reading a file. Duplicate and missing names throw. The grid and list share their row helper this way.

### Unwrap a single element

```js
ZUI.install(function (runtime) {
    var node = runtime.element($("#a"));
    ZionJS.log(String(node === $counter("#a").dom[0]));
});
```

Expected log: `true`. Pass a native node or a single-element jQuery selection. Empty or multiple matches throw.

### What do bank and instances contain?

```js
ZUI.install(function (runtime) {
    var node = runtime.instances["zui-okcancelbox"];
    ZionJS.log(String($(node).parent()[0] === runtime.bank));
});
```

Expected log: `true`. Before its first display the built-in dialog sits in the detached template bank. The instances index holds the original direct children. Use $counter("#a") for a mounted instance.

### Mount and release a clone

```js
ZUI.install(function (runtime) {
    var copy = $("#a").clone().attr("id", "copy");
    copy.insertAfter("#a");
    runtime.mount(copy[0]);
    copy.counter.reset();
    ZionJS.log(String(copy.counter.value()));
    ZUI.unmount(copy);
    copy.remove();
});
```

Expected log: `0`. mount collects fragments before mounting. mountControls only mounts. clear removes children, so release nested components first.

### Filter nodes during layout

```js
ZUI.install(function (runtime) {
    var nodes = runtime.shown(document.body, "#a, #b");
    ZionJS.log(String(nodes.length));
});
```

Expected log: `2`. shown skips elements with hidden on themselves or an ancestor within the scope. It does not detect occlusion. Layout engines live in engines. Applications normally call ZUI.layout() after changes.

### How does part reuse a fragment?

Store a fragment named badge in a detached container. Each call to `part` creates a new node.

```js
ZUI.install(function (runtime) {
    var box = $('<div><span fragment="badge"></span></div>');
    var root = box[0];
    runtime.mount(root);

    $(runtime.part(root, "badge")).text("A").appendTo(box);
    $(runtime.part(root, "badge")).text("B").appendTo(box);
    runtime.mountControls(root);

    ZionJS.log(box.children().first().text() + " / " +
               box.children().last().text());
    ZUI.unmount(root);
    runtime.clear(root);
});
```

The log reads `A / B`. `mount` extracts the fragment. `mountControls` initializes marked controls in the copies. Release instances before emptying the container with `clear`.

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

Continue with the [JavaScript reference](javascript.html), [dynamic conditions](menu.html) or [templates and XML](templates.html).
