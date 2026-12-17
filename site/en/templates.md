## From declaration to DOM

Place counter.zut in zionjs/components and give it the root counter. Every file defines one component. The inner template is CDATA so its HTML need not follow XML rules. A document uses one window. During creation the host parses the XML, runs the compiler and expands the tree. The generated HTML is cached beside the XML. Editing the generated file is temporary.

## Values and control flow

```xml
<note>
  <template><![CDATA[
    <section@{attributes} title="?{hint}">
      <b if="?{title}">#{title}</b>
      {{ children() }}
    </section>
  ]]></template>
</note>
```

Use `<note title="Notice">Saved <strong>today</strong>.</note>` in a window. Keep XML well formed. Native HTML can contain components and vice versa. Output from a template is never evaluated a second time.

- #{expr} escapes the value for HTML. {{ code }} and {% code %} both execute Lua statements without emitting the return value. Use {{ children() }} for mixed content.
- ?{expr} must fill the attribute value. False or nil drops it. The guard if="?{expr}" skips the whole element. Zero and empty strings are truthy.
- @{attributes} forwards common attributes. Inline JS, CSS and event attributes retain their literal source.

## Migrating to 1.0.0.16

Use the DLL and `zionjs/` resources from the [same SDK](https://github.com/cexer/zionjs/releases/tag/v1.0.0.16). For [1.0.0.15](https://github.com/cexer/zionjs/blob/v1.0.0.15/site/en/templates.md), use the earlier syntax. The C ABI remains 1.0.

Remove `zui-` from XML tags. The compiler rejects prefixed declarations even inside native HTML. Preserve internal template identifiers and CSS classes. Rename button to `pushbutton`, label to `static`, check to `checkbox`, input to `editbox`, select to `dropbox`, grid to `gridbox`, menu to `menubox`, confirm to `messagebox` and image to `imagebox`. Read-only multiline text uses `<editbox multiline="true" readonly="true"/>`.

In ZUT, change old `{{expr}}` output to `#{expr}` before moving any statements. A call inside double braces now discards its return value. Replace `${expr}` for optional attributes with `?{expr}`, `if="#{expr}"` with `if="?{expr}"` and `{{include zui-attributes}}` with `@{attributes}`. Leave JavaScript, CSS and native event attributes alone.

```html
{% for i = 1, 3 do %}
  <button title="?{hint}" disabled="?{locked=='true'}">#{i}</button>
{{ end }}
```

One loop can use either spelling. Match each opening delimiter to its own closing delimiter. The attribute expression runs once. For an HTML boolean attribute a true condition emits the name alone. XML flags are strings, so compare them to `"true"` explicitly.

## Native HTML and components

Save the following XML beside a `components/` directory containing `note.zut` from the first example. Text and child elements retain their order.

```xml
<window buttons="close">
  <vlayout padding="12" spacing="8">
    <note title="Export" hint="Local files">Choose a <strong>format</strong>.</note>
    <dropbox height="28">
      <item value="png" selected="true">PNG</item>
      <item value="jpg">JPEG</item>
    </dropbox>
    <gridbox>
      <column title="File"/>
      <column title="Format"/>
      <row><cell>Atlas.png</cell><cell>PNG</cell></row>
    </gridbox>
  </vlayout>
</window>
```

A `listbox` takes one `item` as its repeated row template. A `dropbox` accepts `item` and native `option`. A `menubox` accepts `item` and `separator` in order. Put `tab` inside `tabstrip`, `row` and `column` inside `gridbox`, and `cell` inside `row`. Invalid placements fail at compile time.

## Override a native element

Save this as `components/select.zut` beside your window XML. A plain `<select>` now uses this template. Use `<html:select>` to bypass it. HTML emitted by the template goes directly to WKE, so the inner select does not recurse. The override applies only to files loading that directory. The string-only API has no app directory.

```xml
<select override="true">
  <template><![CDATA[
    <section><select@{attributes}>{{ children() }}</select></section>
  ]]></template>
</select>
```

## Choosing a layout

Use [horizontal](hlayout.html) or [vertical](vlayout.html) layout for a stack. Omitted dimensions share the free space. Use [tiles](tilelayout.html) for a changing column count and [VFL](autolayout.html) for relationships across siblings. After changing content call ZuiLayout.refresh(). Avoid measuring a hidden panel until it has a size.

## Debugging

Call zionjsParseTemplateFile("app/app.xml") before opening a window to inspect generated markup without loading WKE. Copy the returned bytes before parsing again. Check zionjsGetLastError() for a malformed template or mismatched file stem.
