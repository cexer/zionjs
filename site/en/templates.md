**A component template defines how a component becomes HTML.** XML declares each component with a tag and passes its parameters as attributes and child nodes. ZionJS calls the corresponding component template and passes it these parameters. The Lua code in the template uses them to generate HTML for that instance. WKE then renders the resulting document in a window.

## 1. How the window reaches the screen

**Declare a window in XML.** The root element is `window`. The tags inside it specify which components to use, their order and how they nest. Attributes can set titles or dimensions. Child nodes can contain text, native HTML or other components.

**Define a component with a template.** A `.zut` file holds the template. Each instance of a component uses the same template but can supply different text or attributes. ZionJS already provides templates for the built-in controls, so you can use them by writing just the XML.

**Display the page with WKE.** ZionJS combines the HTML from the components into one document. WKE reads it, builds the tree of page elements (the DOM), applies CSS and draws the window. JavaScript can then respond to clicks or update the text.

## 2. Define a component and use it in XML

We’ll build a status notice that says **Saved** in bold. Start with fixed text so you can see exactly which tag becomes which HTML element.

### Define the template

Create `app/components/notice.zut`. Save as UTF-8 with a single `<zui>` root. The first template name, `notice`, matches the file stem. The `template` element holds the HTML to generate. Wrapping it in `CDATA` keeps the XML reader from treating `strong` as part of the template definition itself.

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice"><![CDATA[
    <strong>Saved</strong>
  ]]></template>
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
  <template name="notice"><![CDATA[
    <strong>#{message}</strong>
  ]]></template>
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

The following examples replace only the HTML inside the `CDATA` section of `notice.zut`. Keep the XML declaration, `<zui>` and `<template name="notice">`.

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
<div @{attributes}>{{ children() }}</div>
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
  <template name="select" override="true"><![CDATA[
    <section><select @{attributes}>{{ children() }}</select></section>
  ]]></template>
</zui>
```

In window XML, `<select>` now uses this definition. Write `<html:select>` to bypass it. The HTML returned by the template is never compiled again, so the inner `select` stays native. The override applies to windows that load this directory.

### Component roots and forwarded attributes

`@{root}` receives dynamic bindings and `@{attributes}` forwards common static attributes. Place them together or on different elements. A checkbox uses the outer label as its root and forwards ordinary attributes to its input. In this case this refers to the label. See [dynamic menu bindings](menuitem.html).

Both `@{root}` and `@{attributes}` resolve to named private templates. See [root.zut](root.html) for the actual rules. The current component exposes its bindings as `context.bindings`. Embedded scripts also supply `context.scope` and `context.script`. The helper `attribute(key, value)` adds a separator, escapes the value and omits nil or false.

### From markup to behavior

A static template can stop here. To handle interaction, mark the root with `@{root}` and register behavior in a component script. The next chapter, [Build a component](components.html), uses two buttons to explain module sharing, instance state, events and public methods. First inspect the generated markup below.

## 9. Inspect the generated HTML

Call `zionjsParseTemplateFile("app/app.xml")` to inspect the generated document without opening a window. Check `zionjsGetLastError()` on failure. The string-only API has no application directory, so use the file API for local components.

During a normal launch, ZionJS caches the generated HTML beside the XML. Edit the XML or ZUT source. Drag-and-drop preview renders in memory. Inline JS, CSS and event attributes keep their literal source. Use CDATA when a script contains XML-sensitive characters.

## Templates and default instances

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
