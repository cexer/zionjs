**A template turns one component tag into HTML.** This chapter keeps using the counter: start from the smallest template, then add conditions, per-instance state and dynamic attribute bindings. The complete syntax list and edge rules are in the [Template syntax reference](template-syntax.html).

## 1. Start with the smallest counter template

The `counter.zut` from the quick start is already a complete template:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      #{message}
    </button>
  </template>
</zui>
```

`<zui>` is the file root; `<template name="counter">` says every `<counter>` tag in a window generates this `<button>`. `#{message}` is evaluated while the template is compiled and inserts `message="+1"` from the XML as the button label; `@{attributes}` forwards common attributes such as `id` and `height` from the caller. `<counter id="add" height="32" message="+1"/>` therefore generates `<button type="button" id="add" height="32">+1</button>`.

<!-- COUNTER_SHOT -->

## 2. Add an optional attribute, a default value and an optional element

Give the counter a tooltip `hint` and an optional badge `badge`. Change `counter.zut` to:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes} title="?{hint}">
      {{ local caption = message or "Count" }}
      <span>#{caption}</span>
      <em if="?{badge}" class="zui-counter-badge">#{badge}</em>
    </button>
  </template>
</zui>
```

Use it in the window:

```xml
<window title="Counter" buttons="close" size="360x130" min="320x120">
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1" hint="Add one" badge="new"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

This shows three template mechanisms. `title="?{hint}"` omits the whole attribute when Lua gets `nil` or `false`; with `hint="Add one"` it emits `title="Add one"`. `{{ local caption = message or "Count" }}` is a Lua statement: it defines a variable without writing anything to the page. `#{caption}` then writes that variable with HTML escaping. `if="?{badge}"` controls whether the whole `<em>` element is generated: without `badge`, neither the element nor its content exists. `?{...}` must fill the entire attribute value, and only `false` and `nil` suppress it; `0` and the empty string are kept.

## 3. Give each instance its own state

A template alone produces static HTML. To let each counter count on its own, add a component script and a root marker. Change `counter.zut` to:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="counter.js"/>

  <template name="counter">
    <button type="button" @{root} @{attributes} start="#{start or '0'}" max="#{max or 0}" title="?{hint}">
      {{ local caption = message or "Count" }}
      <span>#{caption}</span> <strong></strong>
    </button>
  </template>
</zui>
```

`<script for="counter" src="counter.js"/>` loads `counter.js` beside the template whenever an application uses the `counter` template. `@{root}` marks the element where the component is mounted and where events and dynamic bindings live; `@{attributes}` still forwards common attributes; `start` and `max` are component-specific parameters that the template must emit explicitly. `<strong></strong>` is an empty element the script fills with the current number.

Save the following as `app/components/counter/counter.js`:

```js
ZUI.install(function () {
    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $value = $button.find("strong");
            var count = Number($button.attr("start")) || 0;

            function show() {
                $value.text(count);
            }

            $button.on("click.counter", function () {
                count++;
                show();
                ZUI.notify(dom, "counted", count);
            });
            show();

            return {
                value: function () { return count; },
                reset: function () { count = 0; show(); }
            };
        },
        unmount: function (dom) {
            $(dom).off(".counter");
        }
    });
});
```

Save the window XML as `app/app.xml` with two `counter` instances:

```xml
<window title="Counters" buttons="close" size="420x170" min="320x140">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <hlayout spacing="8">
      <counter id="a" height="32" message="A" start="2"/>
      <counter id="b" height="32" message="B" start="10"/>
    </hlayout>
    <static id="total">a = 2, b = 10</static>
  </vlayout>
</window>
```

Then save the page script as `app/app.js`:

```js
ZionJS.ready(function () {
    $("#a, #b").on("counted.counter", function () {
        $("#total").text("a = " + $counter("#a").value() + ", b = " + $counter("#b").value());
    });
});
```

Each `<counter>` runs `mount` separately, and the `count` variable in that closure belongs to that one instance: clicking A only changes A's number while B stays at 10. The object returned from `mount` becomes the instance's public interface. The page can reach the same object with `$counter("#a")` or `$("#a").counter` and call `.value()` or `.reset()`; `.dom` is a root jQuery object added by the framework. `ZUI.notify(dom, "counted", count)` dispatches a bubbling DOM event that the page listens to with ordinary jQuery; the number comes from the instance itself instead of being parsed back from the button text.

## 4. Add dynamic attributes and bindings

Some attributes cannot be fixed by the template and must wait until runtime to follow the current instance state. For example, disable the button when the counter reaches its limit. First add two attributes to the instance in the caller XML: `max="3"` is the limit, and `disabled="eval:data.maxed"` is a dynamic binding:

```xml
<window title="Counters" buttons="close" size="420x170" min="320x140">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <hlayout spacing="8">
      <counter id="a" height="32" message="A" start="2" max="3"
               disabled="eval:data.maxed"/>
      <counter id="b" height="32" message="B" start="10"/>
    </hlayout>
    <static id="total">a = 2, b = 10</static>
  </vlayout>
</window>
```

The template already emits `max`, and nothing else needs to mention `disabled` beyond having `@{root}` on the root element. When the compiler sees an `eval:` attribute, it does not write it to the HTML `disabled` attribute; it records a binding, and `root.zut` emits `disabled-if="eval:data.maxed"` on the root. The component script decides when to evaluate it and where to apply the result. Change `counter.js` to:

```js
ZUI.install(function () {
    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $value = $button.find("strong");
            var count = Number($button.attr("start")) || 0;
            var max = Number($button.attr("max")) || 0;

            function apply() {
                $value.text(count);
                $button.prop("disabled",
                    !!ZUI.resolve(dom, "disabled", {maxed: max > 0 && count >= max}, false));
            }

            $button.on("click.counter", function () {
                count++;
                apply();
                ZUI.notify(dom, "counted", count);
            });
            apply();

            return {
                value: function () { return count; },
                reset: function () { count = 0; apply(); }
            };
        },
        unmount: function (dom) {
            $(dom).off(".counter");
        }
    });
});
```

`ZUI.resolve(dom, "disabled", data, false)` reads the `disabled-if` binding on the root and evaluates it with `data = {maxed: max > 0 && count >= max}`; when `maxed` is true the button is disabled. The fourth argument `false` is returned only when no binding exists; a computed `false`, `0` or `null` is kept as is. A starts at 2 with limit 3, so one click makes it 3 and disables it; B has no `max` and keeps counting. Inside the expression `this` is the root element and `data` is the record supplied by the caller; write `data.maxed` rather than a bare variable name. Expressions are trusted code, so never build their source from business data. Besides `eval:` there are `attr:` (reads an existing HTML attribute on the root) and `call:` (calls a named embedded or global function); see the [Template syntax reference](template-syntax.html#runtime-bindings) for their full forms and examples.

## 5. Inspect the generated HTML

To check template output without showing a window, call `zionjsParseTemplateFile("app/app.xml")` and read `zionjsGetLastError()` on failure. At normal startup ZionJS caches generated HTML beside the XML; edit the XML or ZUT sources rather than the cache. Preview mode only builds the document in memory and writes no disk cache.

To see how a mounted component is updated and cleaned up, continue with [Integrating components in business code](components.html); for every template syntax entry see the [Template syntax reference](template-syntax.html).
