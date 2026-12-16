## From declaration to DOM

Place counter.zut in zionjs/components and give it the root zui-counter. Every file defines one component. The inner template is CDATA so its HTML need not follow XML rules. A document uses one zui-window. During creation the host parses the XML, runs the compiler and expands the tree. The generated HTML is cached beside the XML. Editing the generated file is temporary.

## Values and control flow

```xml
<zui-note>
  <template><![CDATA[
    <section{{include zui-attributes}}>
      <b if="#{title}">{{title}}</b>
      <span title="${hint}">{{text()}}</span>
      {{children()}}
    </section>
  ]]></template>
</zui-note>
```

Use `<zui-note title="Notice">Saved</zui-note>` in the window. Double braces escape HTML text. A whole attribute expression suppresses the attribute on false or nil. A false element condition skips the entire subtree. Lua treats zero and the empty string as true. XML values are strings, so compare flags explicitly. Use `this["row-gap"]` for hyphenated attributes. Keep JavaScript values out of template source.

## Choosing a layout

Use [horizontal](hlayout.html) or [vertical](vlayout.html) layout for a stack. Omitted dimensions share the free space. Use [tiles](tilelayout.html) for a changing column count and [VFL](autolayout.html) for relationships across siblings. After changing content call ZuiLayout.refresh(). Avoid measuring a hidden panel until it has a size.

## Debugging

Call zionjsParseTemplateFile("app/app.xml") before opening a window to inspect generated markup without loading WKE. Copy the returned bytes before parsing again. Check zionjsGetLastError() for a malformed template or mismatched file stem.
