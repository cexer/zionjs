**A component template defines how a component becomes HTML.** Start with one real, small template, use it to recognize the template syntax, then go through each syntax in turn; caveats come at the end.

## 1. Start with the counter template

This is `counter.zut` from the [counter example](examples/counter/). The tag `<counter id="add" height="32">+1</counter>` in the window XML becomes the +1 button through this file:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      {{ children() }}
    </button>
  </template>
</zui>
```

Read it from the outside in:

- `<zui>` is the file root; one `.zut` file can declare several `<template>` elements side by side.
- `<template name="counter">` says every `<counter>` tag in a window uses this HTML. The template name usually matches the `.zut` file stem.
- The body is the HTML the tag produces: here a `<button>`.
- `@{attributes}` forwards common attributes from the call site (`id="add"`, `height="32"`) onto the button.
- `{{ children() }}` inserts what sits between the opening and closing `<counter>` tags — here `+1`.

So `<counter id="add" height="32">+1</counter>` produces `<button type="button" id="add" height="32">+1</button>`. The table below lists the syntaxes used in templates, each followed by a detailed section; caveats are collected at the very end.

### Template syntax at a glance

| Syntax | Purpose | Details |
| --- | --- | --- |
| `<template name="x">` | Declares the HTML template for tag `x` | Section 2 |
| `#{expr}` | Evaluates a Lua expression at compile time and emits escaped text | Section 3 |
| `?{expr}` | Inside an attribute value: omits the attribute when the condition is false | Section 4 |
| `if="?{expr}"` | Skips the whole element and subtree when the condition is false | Section 4 |
| `@{attributes}` | Forwards common attributes from the caller | Used by counter; section 9 |
| `@{name}` | Inserts another template fragment | Section 5 |
| `{{ code }}` / `{% code %}` | Runs Lua statements (without emitting output) | Section 6 and the closing note |
| `children()` / `text()` | Emits caller children in order / direct text only | Used by counter; section 6 |
| `@{root}`, `eval:` / `attr:` / `call:` | Marks the behavior root and resolves runtime bindings | Section 10 and [Dynamic attributes & bindings](bindings.html) |
| `override="true"` / `<html:tag>` | Overrides a native HTML tag / bypasses the override | Section 8 |

## 2. Define a component and use it in XML

The examples below switch to a `notice` template, start with fixed text, and verify each syntax from the table one at a time.

### Define the template

Create `app/components/notice.zut`. Save as UTF-8 with a single `<zui>` root. One template must match the file stem, here `notice`. Private templates may precede it. The `template` element holds the HTML to generate.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice">
    <strong>Saved</strong>
  </template>
</zui>
```

### Use the component

Save this as `app/app.xml`. For a file-backed window, ZionJS looks for templates in the `components/` directory next to the XML. The tag `<notice/>` is the reference. No file path or import statement is needed in the markup.

```xml
<window title="Project" buttons="close">
  <notice/>
</window>
```

### Inspect the result

ZionJS replaces `<notice/>` with the following HTML fragment. The surrounding window frame, scripts and styles are omitted here.

```html
<strong>Saved</strong>
```

Run `bin\tests.exe` and drag `app.xml` onto its window. A new window titled **Project** should show **Saved** in bold. Drag the XML file, not the template. Only preview files and templates you trust.

## 3. Pass a value to the template

The fixed notice always says Saved. To reuse it for another state, give the XML instance a `message` attribute and read it in the template. This is the first template expression, `#{expr}`.

**In the template**, replace the fixed text with `#{message}`. The compiler evaluates the Lua expression and escapes the result for HTML.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice">
    <strong>#{message}</strong>
  </template>
</zui>
```

**In the XML**, supply the text for this instance.

```xml
<window title="Project" buttons="close">
  <notice message="Saved"/>
</window>
```

The result is still `<strong>Saved</strong>`. Change only the attribute to `message="Saving…"` and the same template produces `<strong>Saving…</strong>`. Use `&amp;` for an ampersand in XML. The screen shows a single `&`.

## 4. Add optional content

The following examples replace only the HTML in the template body of `notice.zut`. Keep the XML declaration, `<zui>` and `<template name="notice">`.

### Omit an attribute with ?{expr}

Give the notice a tooltip only when the caller supplies a hint. The expression must occupy the whole attribute value.

```html
<strong title="?{hint}">#{message}</strong>
```

With `<notice message="Saved" hint="Local copy"/>` the result is `<strong title="Local copy">Saved</strong>`. Without `hint` the result is `<strong>Saved</strong>`.

Only Lua `false` and `nil` suppress the attribute. Zero and an empty string are retained. For a boolean HTML attribute, write `disabled="?{locked=='true'}"`. XML supplies strings, so compare explicitly. A true result emits `disabled` on its own.

### Omit an element with if

To hide the entire notice when the message is absent, put the condition on `if`. Give the notice a fixed label so you can tell what remains.

```html
<span>Status</span>
<strong if="?{message}">#{message}</strong>
```

For `<notice/>` only `<span>Status</span>` remains. With a message, both elements appear. The compiler consumes `if` and skips the guarded subtree when the condition fails.

## 5. Reuse a template fragment

A caller may need an ID for JavaScript or a class for CSS. Use `@{attributes}` to insert the shared attribute fragment into the opening tag. The fragment reads the current instance. Leave one space before `@{attributes}` in the opening tag. The generated HTML omits that space when there are no attributes to forward.

```html
<strong @{attributes} title="?{hint}">#{message}</strong>
```

For `<notice id="state" message="Saved"/>` the result is `<strong id="state">Saved</strong>`. The `message` attribute is consumed by the template and does not leak into the HTML.

## 6. Run Lua statements

A code block can compute a value without writing anything to the page. Here `local` defines a variable, then the output expression inserts it. Omitting the message now displays a fallback.

```html
{{ local caption = message or "Saving…" }}
<strong>#{caption}</strong>
```

### Render the children in order

A message can also contain markup. Put `{{ children() }}` where you want the content from the XML to appear. This function writes the children directly, including text between tags.

```html
<div @{attributes}>
  {{ children() }}
</div>
```

For `<notice>File <strong>Atlas</strong> saved.</notice>` the result is `<div>File <strong>Atlas</strong> saved.</div>`. Use `text()` only when you need the direct text without the nested markup.

### Repeat a notice

For a numbered list, open the loop before the element and close it afterwards. `count` comes from XML as a string. Convert it with `tonumber` before looping.

```html
{{ for i = 1, tonumber(count) or 1 do }}
  <div>#{i}. #{message}</div>
{{ end }}
```

`<notice count="2" message="Saved"/>` displays two lines, **1. Saved** and **2. Saved**.

## 7. Combine HTML and components

A native HTML tag keeps its normal meaning. A component tag expands through a template. Both can occur inside the same element, in the original order. Keep the input well-formed XML, including quotes and closing tags.

```xml
<window title="Project" buttons="close">
  <vlayout padding="12" spacing="8">
    <div>Choose a <strong>format</strong></div>
    <dropbox height="28">
      <item value="png">PNG</item>
      <item value="jpg">JPEG</item>
    </dropbox>
    <pushbutton height="30">Save</pushbutton>
  </vlayout>
</window>
```

The direct parent gives `item` its meaning. In a [dropbox](select.html) it is one option. A [listbox](listbox.html) uses one item as a repeating row template. A [menubox](menu.html) lists commands and separators. For a table, place `column` and `row` under [gridbox](grid.html), then `cell` under `row`. Place `tab` under [tabstrip](tabstrip.html).

The example stacks controls with [vlayout](vlayout.html). Use [hlayout](hlayout.html) for a row, [tilelayout](tilelayout.html) for a wrapping grid and [autolayout](autolayout.html) for constraints between elements.

## 8. Override a native tag

Use an override when every native select in one application needs the same wrapper. Save this definition as `app/components/select.zut`. The compiler requires `override="true"` because the name belongs to HTML.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="select" override="true">
    <section><select @{attributes}>
      {{ children() }}
    </select></section>
  </template>
</zui>
```

In window XML, `<select>` now uses this definition. Write `<html:select>` to bypass it. The HTML returned by the template is never compiled again, so the inner `select` stays native. The override applies to windows that load this directory.

## 9. @{attributes} forwards common attributes

`@{attributes}` includes [attributes.zut](attributes.html). Put it on the HTML element that should receive common attributes. For example, `<pushbutton id="save" width="96" command="save">Save</pushbutton>` renders a button. The fragment supplies `id` and `width`. The button template explicitly maps `command` to `invoke`.

```xml
<pushbutton id="save" width="96" command="save" tooltip="Save">Save</pushbutton>
```

Generated HTML

```html
<button type="button" zui-init="pushbutton" id="save" class="zui-pushbutton" width="96" tooltip="Save"
            invoke="save">Save</button>
```

### Which attributes are forwarded?

- Identity and styling include `id`, `name`, `class` and `tooltip`.
- Size and orientation include `width`, `height`, `axis`, `align`, `minimum` and `share`.
- Layout includes `spacing`, `padding`, `inset`, `distribute`, `columns`, `column-width`, `column-gap`, `row-gap` and `scroll`.

Ordinary components use this list. Built-in templates normally prepend a component class unless they manage the class themselves. A template that overrides a native tag forwards all ordinary attributes through this fragment. The helper `attribute(key, value)` adds spacing, escapes the value and omits Lua nil and false. The string `"false"` is preserved. Handle component-specific attributes explicitly in the template.

### The fragments can target different elements

```html
<label zui-init="checkbox" class="zui-checkbox">
  <input type="checkbox" id="pin">
  <span i18n="Pin"></span>
</label>
```

The checkbox puts `@{root}` on its outer label and `@{attributes}` on the inner input. Given `<checkbox id="pin" title="Pin"/>`, `$("#pin")` selects the input and `$("#pin").closest("label").checkbox` returns the component instance. A dynamic expression receives the outer label as `this`. Read the checked state with `$("#pin").closest("label").checkbox.checked()`.

When designing a template, choose the element that owns events, instance state and dynamic bindings. Then decide where id and dimensions belong. If both decisions point to the same element, write `<button @{root} @{attributes}>`.

## 10. @{root} marks the root and its bindings

Place `@{root}` in the opening tag of the element that owns component behavior and dynamic bindings. This private template from [root.zut](root.html) writes attributes on that element without adding a wrapper.

### From XML to runtime

The same menu item can have different states for different rows. With `disabled="true"`, the template emits a disabled control. With `disabled="eval:data.locked"`, the Lua compiler moves the binding out of the ordinary attributes into `context.bindings`. The root emits `disabled-if="eval:data.locked"`. No JavaScript runs at this point and the browser receives no native disabled attribute for that expression.

```xml
<item title="Run" command="run" disabled="eval:data.locked"/>
```

Generated button attributes (excerpt)

```html
<button type="button" disabled-if="eval:data.locked"
        class="zui-menuitem" invoke="run">…</button>
```

When the component needs a decision, it calls `ZUI.resolve(dom, "disabled", data, false)`. This reads the element's `disabled-if` binding and returns the result. The menu applies it to the button each time the menu opens for a row. A custom component decides which attributes it consumes, when to read them and how to apply them. Writing `visible="eval:..."` alone does not toggle every control.

- `dom` is the element marked with `@{root}`. A menu item uses the button cloned for the current popup.
- `data` is supplied by the caller. The menu passes the row record. A component that omits this argument leaves it `undefined`.
- The fourth argument applies only if the binding is absent. A result of `false`, `0` or `null` is preserved. Evaluation errors throw. The menu logs the error and skips that item.

### eval: Evaluate a JavaScript expression

```xml
<item title="Run" command="run"
      disabled="eval:data &amp;&amp; data.locked"/>
```

`disabled="eval:data &amp;&amp; data.locked"` disables the item when the current record is locked. XML decodes `&amp;&amp;` to JavaScript `&&`. In the expression, `this` refers to the root element and `data` to the supplied record. Conditions can be combined, for example `eval:this.checked && data && data.editable`. In XML also escape less-than as `&lt;`.

The runtime caches the function by expression text and computes the value on every call. Use `data.locked` explicitly. An unqualified `locked` can read a global variable. Use JavaScript supported by WKE. Load trusted templates only and pass external data as arguments.

### call: Call a named function

```xml
<item title="Pin" command="pin" checked="call:isPinned">
  <script embed="true"><![CDATA[
    function isPinned(dom, data) {
        return !!data && data.pinned === true;
    }
  ]]></script>
</item>
```

Write `checked="call:isPinned"` with a function name, without parentheses or a property path. When the component calls `ZUI.resolve`, the function receives `isPinned(dom, data)` with `this === dom`. For complex conditions, place a `<script embed="true">` directly inside the declaration. The root stores the script and its scope ID in `zui-embed` and `zui-scope`.

Lookup starts in the declaration's embedded scope and falls back to a global function on the current window only if the local function is absent. Two menu items may each define `isPinned`. A false result or exception never retries the global function. Clones of the same declaration share its cached scope. Keep row state in data.

### attr: Read an HTML attribute on the root

```xml
<item title="Run" command="run" visible="attr:invoke"/>
```

`visible="attr:invoke"` reads the button's `invoke` attribute. The template maps `command="run"` to `invoke="run"`. The result is the string `"run"`, which makes the item visible. Missing attributes return `null`. The string `"false"` is truthy. Compare strings explicitly when a boolean is needed.

`attr:value` reads the HTML attribute. `eval:this.value` reads the current input value. These can differ after an edit. Use `eval:this.checked` for the live checked state when the root is the input.

### Try it with two records

Save both files in the same directory. Start with `jobs.xml`.

```xml
<window title="Jobs" buttons="close" size="480x320">
  <listbox id="jobs">
    <item><span field="name"/></item>
    <menubox>
      <item title="Run" command="run"
            visible="attr:invoke"
            disabled="eval:data &amp;&amp; data.locked"
            checked="call:isPinned">
        <script embed="true"><![CDATA[
          function isPinned(dom, data) {
              return !!data && data.pinned === true;
          }
        ]]></script>
      </item>
    </menubox>
  </listbox>
  <script src="jobs.js"/>
</window>
```

Save `jobs.js` and drop the XML onto an open `tests.exe` window.

```js
ZionJS.ready(function () {
    $listbox("#jobs").rows([
        {name: "Atlas", locked: false, pinned: true},
        {name: "Boreal", locked: true, pinned: false}
    ], {
        choose: function (action, row) {
            ZionJS.log(action + " " + row.name);
        }
    });
});
```

Right-click Atlas. Run is enabled and checked. Choosing it logs `run Atlas`. Right-click Boreal. Run is disabled and unchecked. Both show Run because the button has `invoke="run"`. Open Atlas again to see its state recomputed.

Inspect the generated menu button for `visible-if="attr:invoke"`, `disabled-if="eval:data &amp;&amp; data.locked"` and `checked-if="call:isPinned"`. Use the plain attribute name in XML. The template adds `-if`. For decisions already known when generating HTML, use Lua's `#{...}`, `?{...}` and `if="?{...}"` template forms.

### From markup to behavior

A static template can stop here. To handle interaction, mark the root with `@{root}` and register behavior in a component script. The next chapter, [Build a component](components.html), uses two buttons to explain module sharing, instance state, events and public methods. First inspect the generated markup below.

## 11. Inspect the generated HTML

Call `zionjsParseTemplateFile("app/app.xml")` to inspect the generated document without opening a window. Check `zionjsGetLastError()` on failure. The string-only API has no application directory, so use the file API for local components.

During a normal launch, ZionJS caches the generated HTML beside the XML. Edit the XML or ZUT source. Drag-and-drop preview renders in memory. Inline JS, CSS and event attributes keep their literal source. In application XML, use CDATA when a script contains XML-sensitive characters.

## Templates and default instances

For example, `menubox.zut` declares the shared popup `menu`. The editor declares `editmenu` with `menubox`, `item` and `separator` in `editbox.zut`. Opening it resolves the available actions against the current selection and read-only state.

Each `<template name="…">` under `<zui>` defines how to render a component. Sibling component elements declare default instances. Each instance needs a unique id. The compiler registers all templates before resolving instances so declaration order does not matter. Most files contain only templates.

Here is the complete `messagebox.zut`. The template defines the structure. The default instance `zui-okcancelbox` supplies two buttons. Each label selects a translation and each command supplies a result.

```xml
<!-- MESSAGEBOX_ZUT -->
```

Every window stores its defaults and tab panels in `#zui-templates`. Initialization detaches the container and retains its nodes. `$messagebox()` gets the built-in controller. The first show attaches its root to the document. Declare a [custom message box](confirm.html) in application XML to supply your own buttons.

### Local child tags

The main template in `menubox.zut` declares `children="item:menuitem separator:menusep"`. The left side names an XML child and the right side names its template. A single name uses the same spelling for both. Set `private="true"` on a template that should not be used as a standalone control.

- In `menubox`, `item` and `separator` use `menuitem` and `menusep`.
- An `item` in `listbox` uses `listitem`. In `dropbox` it uses `dropitem`.
- In `gridbox`, `column` and `row` use `gridcol` and `gridrow`. The row’s `cell` uses `gridcell`. All four templates live in `gridbox.zut`.

### Nest components inside a template

Write `<pushbutton command="accept"/>` directly in the template body. The compiler registers all component names first, then resolves nested tags independently of file order. Cycles are errors. Native HTML, scripts and styles retain their own semantics. Text produced by expressions is never evaluated again as template code.

Nested components have their own attributes and children. For example, `<pushbutton label="button.ok" command="accept"/>` passes a translation key and an action to the button. With `label="#{title}"`, the outer template evaluates title before passing the result to the button.

### Identify the direct caller

The Lua variable `includedBy` names the template that directly used `@{...}`. When `window` includes `titlebar`, the title bar sees `"window"`. If the title bar includes another template, the next template sees `"titlebar"`. Built-in names omit the internal `zui-` prefix.

XML children, independent prototypes and entries rendered through `children()` receive `nil`. XML ancestry alone does not set this variable.

## Appendix: Another spelling for Lua blocks

You may also write `{% code %}`. It executes exactly the same Lua statements as `{{ code }}`. For example, the loop above can use `{% for i = 1, tonumber(count) or 1 do %}` and `{% end %}`. Keep each delimiter pair intact.

## Complete template rule summary

| Syntax or concept | Stage | Meaning | Boundary |
| --- | --- | --- | --- |
| `<template name="x">` / `<script for="x" src="x.js"/>` | File structure | Declares the HTML rule for tag `x` and its behavior module; plain `<script>` under `<zui>` runs inline as raw JS | Private templates use `private="true"`; one main template matches the `.zut` stem |
| `#{expr}` | Compile (Lua) | Evaluates a Lua expression and emits HTML-escaped text | Values are strings from XML unless converted; not recompiled |
| `?{expr}` | Compile (Lua) | Inside an attribute value: omits the attribute for `false`/`nil` | Must occupy the entire attribute value; `0`/empty string are kept |
| `if="?{expr}"` | Compile (Lua) | Includes or skips the whole element and subtree | Condition is consumed; use XML escaping for operators |
| `@{name}` | Compile (Lua) | Inserts another template's output | Cycles are errors; built-in names omit `zui-` |
| `{{ code }}` / `{% code %}` | Compile (Lua) | Executes Lua statements without emitting their return value | Own lines avoid whitespace surprises; delimiters stay paired |
| `children()` / `text()` | Compile (Lua) | Emits child nodes in order / direct text only | Children are raw strings from the calling XML; not recompiled |
| `@{attributes}` | Compile → root | Forwards the common attribute fragment to an element | Keep a space before it in the opening tag; placed where id/size belong |
| `@{root}` | Compile → runtime | Marks the element owning instance state, events and dynamic bindings | Usually paired with `@{attributes}` on the same element |
| `eval:` / `attr:` / `call:` | Runtime (component) | Deferred decision resolved by `ZUI.resolve(dom, name, data, fallback)` | Component decides when to resolve and which property to apply; expressions are trusted code |
| `override="true"` / `<html:tag>` | Compile | Replaces a native tag globally for windows loading that directory / bypasses the override | Template output is never compiled again |
| `children="item:menuitem …"` | Compile | Maps local child tags to child templates | Child tags are scoped to the direct parent component |
| `includedBy` | Compile (Lua) | Name of the template that directly included the current template | XML children and default instances see `nil` |

For runtime binding details and examples, continue with [Dynamic attributes & bindings](bindings.html); for behavior, state and public APIs after the template emits HTML, continue with [Components & business integration](components.html).

## Caveats: ZUT reads declaration bodies as raw text

ZUT uses an XML envelope. Write HTML, Lua or JavaScript directly in the bodies of `<template>` and non-self-closing `<script>` declarations directly under `<zui>`. ZionJS protects those bodies before pugixml parses the surrounding structure. Omit CDATA wrappers. A generic XML reader may reject the unprocessed .zut file.

- Give Lua statements their own lines. For example, place `{{ children() }}` on a separate line between the opening and closing tags. Formatting whitespace between tags and standalone statements adds no extra text. Use `&nbsp;` for an explicit nonbreaking space.
- Use `{{ if n < 3 then }}` in a template or `a < b && ready` in a script. Entity references remain literal at this stage. For example, use `&amp;` in template HTML to display an ampersand. ZionJS handles `]]>` automatically.
- The corresponding `</template>` or `</script>` ends the body even inside a string. Construct a literal closing tag from separate pieces, for example `"</" + "script>"` in JavaScript. Declare multiple templates as siblings. Use component tags inside a template, but do not nest `<template>` declarations.
- HTML, CSS and page scripts inside a template stay together. External declarations such as `<script for="counter" src="counter.js"/>` use normal XML syntax.
- Opening tag attributes, default instances and application files such as `app.xml` still use XML. Write `a &amp;&amp; b` in XML attributes and use CDATA as needed in inline application scripts. The raw body rule applies only to ZUT.
