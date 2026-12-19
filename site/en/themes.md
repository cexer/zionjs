**A theme is data-driven CSS, not a template switch.** One document markup can be rendered with Win98, Windows XP (Luna Blue) or Modern simply by changing the selected theme name. Each component owns its base structure styles and its per-theme overrides beside the `.zut`; shared theme files set document colors, typography and scrollbars.

<!-- GALLERY_PREVIEW -->

## 1. Concept: the three-layer style model

Before editing any CSS, know which layer owns what.

| Layer | Files | Owns | Typical edit |
| --- | --- | --- | --- |
| **Reset and layout** | [ui.css](bin/zionjs/ui.css) | Box sizing, inherited fonts, hidden elements, base document rules | Rarely; framework level |
| **Component base** | e.g. [gridbox.css](bin/zionjs/components/gridbox/gridbox.css) | Structure and interaction states shared by every theme | Fix geometry or a state shared by all themes |
| **Theme palette** | `bin/zionjs/themes/win98.css`, `winxp.css`, `modern.css` (or custom `name.css`) | Document colors, typography, scrollbars | Define a new theme or tune a built-in |
| **Component theme override** | e.g. `gridbox.win98.css`, `pushbutton.modern.css` | Skin for one component under one theme | Draw a bevel, tab seam or skinned button |
| **Application style** | Your own CSS | Business states such as `.managed` or `.primary` | Add app-specific emphasis without touching framework files |

The cascade order is fixed: reset → component base → selected theme → selected component overrides → application styles. Later rules of equal specificity win, so target stable component classes such as `.zui-gridcell` instead of bare `td` or translated labels. A component with no override for the active theme simply keeps its base style.

Built-in theme names: omitting `theme` (or using `theme="win98"`) selects **Win98**; `theme="winxp"` selects **Windows XP (Luna Blue)**; `theme="modern"` selects **Modern**. A theme name must contain only letters, digits, hyphens and underscores and map to `<name>.css` under `bin/zionjs/themes/`. Adding a CSS file there makes it available after restart; it does not change component overrides until those overrides are declared beside the component.

## 2. Mechanism: declare component resources

A component does not guess stylesheet files. Its `.zut` declares every dependency explicitly at the root, above the templates. This excerpt is from [gridbox.zut](bin/zionjs/components/gridbox/gridbox.zut):

```xml
<style for="gridbox" src="gridbox.css"/>
<style for="gridbox" theme="win98" src="gridbox.win98.css"/>
<style for="gridbox" theme="winxp" src="gridbox.winxp.css"/>
<style for="gridbox" theme="modern" src="gridbox.modern.css"/>
```

Rules:

- `for` names the template that owns the file. Omitting `theme` includes the file for every theme; specifying `theme` includes it only when that theme is active.
- Component styles must be external files; the compiler uses only explicit declarations. It does not infer paths or rewrite selectors. Window XML still supports inline styles.
- Paths resolve relative to the declaring ZUT and must stay inside `components/`. Shared layout files live in `components/layout/`, splitters in `components/splitter/`; `root.zut`, `attributes.zut` and `rows.js` stay at the components root.
- The compiler collects dependencies of every template actually used, including default instances and lazily prepared tab panels. Repeated instances share one copy per path and theme; adjacent base sheets are combined for WKE.
- Choose the narrowest layer for a change: shared geometry goes in the component base file; a Win98 bevel goes in `gridbox.win98.css`; a business highlight goes in application CSS.
- For the Modern tab seam, see [tabstrip.modern.css](bin/zionjs/components/tabstrip/tabstrip.modern.css) and [panel.modern.css](bin/zionjs/components/panel/panel.modern.css): the 32 px selected tab extends 1 px over the 31 px strip to cover the top panel rule while the border remains visible outside the selection.

## 3. Build a custom theme from scratch

Create `bin/zionjs/themes/ink.css` for document-wide defaults:

```css
body.ink {
  background: #eef7f5;
  color: #153d38;
  font: 13px/1.4 "Segoe UI", sans-serif;
}
```

Then, if this theme needs a different primary button, declare the component override in `components/pushbutton/pushbutton.zut`:

```xml
<style for="pushbutton" theme="ink" src="pushbutton.ink.css"/>
```

Save the override next to it as `pushbutton.ink.css` (the class `.primary` comes from the window markup below):

```css
.zui-pushbutton.primary {
  background: #12584f;
  color: white;
  border: 1px solid #09423b;
}
.zui-pushbutton.primary:hover {
  background: #197265;
}
```

Ship the component CSS with its ZUT. Adding only `ink.css` to the themes directory does not load a button override.

## 4. Preview, switch and verify

Drop this XML onto an open `tests.exe` window:

```xml
<window title="Ink" theme="ink" size="480x320" buttons="close">
  <hlayout padding="16" spacing="8">
    <pushbutton>Cancel</pushbutton>
    <pushbutton class="primary">Save</pushbutton>
  </hlayout>
</window>
```

Read the current name with `ZUI.theme()` or switch at runtime with `ZUI.theme("modern")`. The host loads the complete selected style set (theme file plus matching component overrides) before replacing the active rules and reflowing; a component with no matching override keeps its base style. If a declared file is missing or fails to load, the switch throws and leaves the previous theme intact. See the [`ZUI.theme` reference](javascript.html#ZUI.theme).

Reopening a window reads external CSS even when the generated HTML is a cache hit, so editing CSS requires no cache cleanup. Verification checklist in real WKE:

- Check hover, focus-visible and disabled states with a pointer and keyboard.
- Verify long labels, resizing to the minimum window size and scrolling regions.
- Select every tab and confirm the tab/panel seam, border and background remain correct.
- Switch away from the custom theme and back: component overrides must be removed and restored without recreating controls.

The Modern tab has a blue top edge and joins the content panel without a bottom divider. If a style rule does not appear in WKE, first confirm the cascade layer and selector specificity rather than adding `!important`.
