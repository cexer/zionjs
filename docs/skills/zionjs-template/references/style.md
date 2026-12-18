# ZionJS style and syntax

## Format for reading

Use UTF-8. Indent XML and ZUT by two spaces and standalone JS by four. Put a space after the tag name before `@{root}` or `@{attributes}`. Align continuation attributes, break at attribute boundaries and keep short tags intact. Leave a blank line between sibling declarations. Put Lua statements on their own lines, including `children()`, `if`, `else` and `end`. Multiline blocks have delimiters on their own lines. Keep short value expressions inline.

Avoid `<td>{{ if ...`, `}}<img`, `}}{{ children() }}`, `<button@{attributes}>` and leaving a bare `<i` at the end of the previous line. Use this shape instead.

```xml
<template name="gridcell" private="true">
  <td @{root} class="zui-gridcell" field="?{field}">
    {{ if image then }}
      <img alt="" image="#{image}" hidden><span></span>
    {{ end }}
    {{ children() }}
  </td>
</template>
```

The adjacent image and span are intentional. A newline between inline-block elements can create a text node. In WKE a 5 px slider gap became 8 px from one collapsed space. Inspect generated nodes and compare the edges with `getBoundingClientRect()`. Standalone Lua statements can absorb indentation next to tags. Preserve intentional word spaces. Avoid global whitespace stripping or compensating with theme offsets.

Use business comments in application XML to explain what the user configures. Use XML comments in the envelope, HTML comments in markup, Lua comments inside Lua blocks and native comments in JS or CSS. A Lua line comment consumes a closing delimiter on the same line. Use `{{ --[[ note ]] }}` or put the closing delimiter on its own line.

## Names and structure

- Use compact lowercase tags without a framework prefix. Prefer `pushbutton`, `static`, `editbox`, `checkbox`, `dropbox`, `imagebox`, `groupbox`, `messagebox`, `tabstrip`, `tablayout`, `hlayout`, `vlayout`, `autolayout`, `hsplitter` and `vsplitter`. Use editbox flags for multiline and read-only states. Keep `zui-` for internal DOM attributes and framework styling.
- Use lowercase hyphenated IDs and multiword attributes such as `profile-list`, `initial-width`, `min-height`. Prefer descriptive terms. Avoid inventing colon or data- prefixes. Forward only supported attributes. The declaration uses `command`, the resulting button may use `invoke`.
- Interpret local child names through their immediate parent. `gridbox > column` maps to gridcol. `gridbox > row > cell` maps to gridrow and gridcell. listbox, dropbox and menubox map item to listitem, dropitem and menuitem. Use separator for a menu break. A tab belongs to tabstrip and its target names a panel inside tablayout. The panel does not need a reverse binding.
- Use short, meaningful JS methods. Do not inject a component's individual methods into jQuery. Use jQuery for selection and event wiring, native DOM where needed for actual measurements and event dispatch.

## Source boundaries

Keep the XML header and one `<zui>` root. One template must match the file stem. Private helpers may precede it, as titlebar precedes window. Place top-level external script declarations before the template, short inline initializers after it. Keep page scripts in the page. The for attribute selects a dependency, src chooses its source. Both execute as written.

Direct template and script bodies in ZUT are raw text. Omit CDATA wrappers. A literal closing delimiter ends a body even in a string. Split literal closing tags when needed. Compose components freely but declare templates as siblings. Use `tools/zut_source.py` to read ZUT metadata. Standard XML readers can reject unprocessed ZUT. Application XML, default instances and envelope attributes still require XML escaping. In application XML use CDATA for inline scripts containing XML metacharacters.

| Intent | Use | Check |
| --- | --- | --- |
| Escaped value | `#{title}` | Lua evaluation during HTML generation |
| Optional attribute | `title="?{hint}"` | Whole attribute value only. Lua nil and false omit it. Zero and empty strings are truthy. |
| Optional element | `if="?{image}"` | Omits the whole element at generation time |
| Include | `@{root}` and `@{attributes}` | Root receives mount and binding metadata. Attributes forwards common static values. Explicit inclusion sets includedBy. |
| Lua statements | `{{ if enabled then }}` and `{{ end }}` | `{% ... %}` has identical semantics. Prefer one spelling per example. Express nesting in Lua. |

## Deferred bindings

For an item inside a menu in application XML, use the following pattern.

```xml
<item command="open" title="Open"
      visible="call:canOpen" disabled="eval:data &amp;&amp; data.locked">
  <script embed="true"><![CDATA[
    function canOpen(dom, data) {
        return !!data && data.hasProfile;
    }
  ]]></script>
</item>
```

The root stores deferred bindings. The consuming component calls `ZUI.resolve(dom, "visible", data, true)` when needed. The fallback applies only when the binding is absent. Do not author the generated visible-if attribute in application XML.

- `eval:` runs a JS expression with the root as this and optional data supplied by the caller. Use explicit `data.field` or `this.field`. Avoid with and bare business identifiers.
- `call:` names a function without parentheses. Embedded functions have priority. Only a missing local function falls back to a window function. Two declarations can use the same local name.
- `attr:invoke` reads the HTML attribute. The string "false" is truthy. Read a live input value with `eval:this.value`. For a checkbox, the root is the label and the ID may belong to its input. Use `$("#pin").closest("label").checkbox`.

## Layout and WKE

Windows use `size="800x600"` and optional min/max pairs. Omit the default win98 theme. The window's internal vlayout positions the private title bar or drag strip above a borderless panel. Keep axis off windows and panels. Use `panel border="true"` for a tab-style frame.

Choose an explicit layout for siblings. Use width on horizontal tracks and height on vertical tracks. Omit fill. Bare `32` means pixels, `32%` means a percentage. Check the native interpretation of borrowed attributes such as width, height and size against measured rectangles. Splitters resize the preceding pane. Sliders use native min, max and value.

Scope AutoLayout to a coherent group. Reference direct child names in VFL. Set gaps in the constraints, omit spacing and fallback, and surface constraint errors. Check [the implementation](../../../../bin/zionjs/components/layout/autolayout.zut).

Use ES5-compatible code and CSS tested with the bundled WKE. Check hover, focus, disabled, drag, scrolling and resize. Verify Win98 bevels, XP corners and text, and the modern theme individually. Prefer a default arrow for ordinary buttons, tabs and list rows and a resize cursor at drag handles.

## Component CSS and theme ownership

Keep the document baseline in `bin/zionjs/ui.css`. Only shared typography, backgrounds, colors and scrollbars belong in `themes/win98.css`, `themes/winxp.css` or `themes/modern.css`. The default selection is win98. Modern uses the literal identifier `modern`. The application owns business states. Scope all control geometry and interaction rules to the owning component.

Use the [gridbox declaration](../../../../bin/zionjs/components/gridbox/gridbox.zut) as a pattern. In a ZUT file, put explicit external references directly under `<zui>` above the template.

```xml
<style for="gridbox" src="gridbox.css"/>
<style for="gridbox" theme="modern" src="gridbox.modern.css"/>
```

- Component CSS requires src. Keep styles in separate files. The loader resolves paths relative to the declaring ZUT, including `../rows.js` for a shared script. Stay within the components tree. Window XML uses its own directory.
- A missing theme attribute applies to all themes. A missing declaration contributes no override. A missing declared stylesheet should fail when selected. A file name alone never registers an override. Use one declaration per needed file. No directory scan for skins.
- Order rules by document baseline, component base, document theme, component theme and application. Keep selectors low in specificity. Use stable classes such as `.zui-gridcol`. Avoid application IDs, translated captions, accidental sibling order and global button or table rules. Check nested native HTML for leakage.
- Use `ZUI.theme()` to read the selected name and `ZUI.theme("modern")` to switch. Preserve unrelated body classes, input values and live component roots. A failed switch must leave the active set intact.
- The host combines adjacent component CSS before WKE processes the page. Splitting that bundle into numerous style nodes can change font fallback in WKE. Test actual text widths. Compare the selected tab and panel edges in CSS pixels and rendered pixels. Test controls inside lazy tabs and dynamically generated rows.
- When adding a new skin, start with one public theme file. Add overrides only for controls that need them. Cover the runtime paths in [the CSS regression](../../../../tests/component_styles.py) and keep the [theme tutorial](../../../../site/en/themes.md) executable.
