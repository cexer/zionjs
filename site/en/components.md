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

Loading `runtime.js` creates one runtime per window document. `ZUI.install(fn)` immediately calls `fn(runtime)`. Every module in that document receives the same object. Calling install twice runs the callback twice. External script paths are deduplicated separately. Reloading or opening another window creates a fresh runtime.

- The runtime maintains shared module exports, event subscriptions, layout engines and template nodes. `runtime.bank` holds the detached template container. `runtime.instances` indexes its direct children by ID. To find a live control, use its component accessor.
- Keep helpers shared by one component type inside its install closure. Here `number` belongs there. Avoid adding fields to runtime.
- Keep values, listeners and cleanup functions in the mount closure or the instance context. A count declared in the install closure would make A and B share one number.

### From page load to mounted instances

1. Lua generates the document and collects the scripts required by its components. JavaScript runs later.
2. WKE loads the framework and component scripts. `install` supplies the runtime and `component` registers the definition. No counter has mounted yet.
3. `ZUI.mount(document)` extracts template fragments and initializes marked controls in the current document. A deferred panel may mount during background preparation or when selected.
4. Application code subscribes in `ZionJS.ready`. Clicking A invokes the handler for A and updates only that count.

A component that only counts locally can call `ZUI.component` directly. This example uses `install` to access `runtime.notify`. The JavaScript runtime belongs to this document. The native C++ ZionJSRuntime manages windows and the message loop.

### Choosing the right tool

Use `runtime.notify(dom, type, detail)` to deliver a component event to application code. Use `runtime.on(name, fn)` and `runtime.emit(name, value)` to communicate between modules in one document without dispatching a DOM event. Register page-wide listeners in install so each mount does not add another listener. Use jQuery `.on()` for application events.

For shared implementations, a provider registers a function with `runtime.provide("rows", attachRows)`. Grid and list modules get it with `runtime.require("rows")` and pass their own roots. Duplicate registrations and missing dependencies raise errors. Declare the provider script first. Calling require never loads a file.

`runtime.part(owner, key)` clones a stored fragment. `runtime.mount(root)` extracts fragments and mounts a new subtree. `runtime.mountControls(root)` only initializes marked roots. `runtime.element` unwraps a single match. `runtime.clear` removes children, so unmount them first. Layout modules use `runtime.shown` and `runtime.engines`. Applications usually just call `ZUI.layout()`.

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
