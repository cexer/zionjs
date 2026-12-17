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

Use <note title="Notice">Saved <strong>today</strong>.</note> in a window. Keep XML well formed. Native HTML can contain components and vice versa. Output from a template is never evaluated a second time.

- #{expr} escapes the value for HTML. {{ code }} and {% code %} both execute Lua statements without emitting the return value. Use {{ children() }} for mixed content.
- ?{expr} must fill the attribute value. False or nil drops it. The guard if="?{expr}" skips the whole element. Zero and empty strings are truthy.
- @{attributes} forwards common attributes. Inline JS, CSS and event attributes retain their literal source.

A trusted XML file can have its own components/ directory. Native names require override="true" on the template definition. Use html:select to bypass an override. Only the direct parent interprets item, separator, column, row, cell and tab.


## Choosing a layout

Use [horizontal](hlayout.html) or [vertical](vlayout.html) layout for a stack. Omitted dimensions share the free space. Use [tiles](tilelayout.html) for a changing column count and [VFL](autolayout.html) for relationships across siblings. After changing content call ZuiLayout.refresh(). Avoid measuring a hidden panel until it has a size.

## Debugging

Call zionjsParseTemplateFile("app/app.xml") before opening a window to inspect generated markup without loading WKE. Copy the returned bytes before parsing again. Check zionjsGetLastError() for a malformed template or mismatched file stem.
