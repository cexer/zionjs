A component combines a structure, a behavior and a public API. The ZUT template describes the HTML. JavaScript handles interaction. Window XML places each instance and supplies its parameters. A component that only displays fixed content can stop at the template.

## Start with the caller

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

Continue with the [JavaScript reference](javascript.html), [dynamic conditions](menu.html) or [templates and XML](templates.html).
