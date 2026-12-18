A theme sets the shared document appearance. Each component owns its structure and any theme-specific details. Omit `theme` for Win98, use `theme="winxp"` for XP or `theme="modern"` for Modern.

<!-- GALLERY_PREVIEW -->

## 1. Follow the cascade

1. [ui.css](bin/zionjs/ui.css) sets document sizing, box sizing, inherited fonts and hidden behavior.
2. Component base styles such as [gridbox.css](bin/zionjs/components/gridbox/gridbox.css) define structure and basic interaction states.
3. The selected theme in `bin/zionjs/themes/` supplies document colors, typography and scrollbars. The built-in files are `win98.css`, `winxp.css` and `modern.css`.
4. Component overrides such as [gridbox.win98.css](bin/zionjs/components/gridbox/gridbox.win98.css) draw the selected skin.
5. Application styles describe application states. Later rules of equal specificity win.

## 2. Declare component resources

Place style references under the ZUT root above the template. This excerpt is from [gridbox.zut](bin/zionjs/components/gridbox/gridbox.zut).

```xml
<style for="gridbox" src="gridbox.css"/>
<style for="gridbox" theme="win98" src="gridbox.win98.css"/>
<style for="gridbox" theme="winxp" src="gridbox.winxp.css"/>
<style for="gridbox" theme="modern" src="gridbox.modern.css"/>
```

`for` names the template. Omitting `theme` includes the file for every theme. Component styles require external files. The compiler only uses explicit declarations. It does not infer paths or rewrite selectors. Window XML still supports inline styles.

Resolve component resources relative to their declaring ZUT. Use `../rows.js` for a shared file one folder up. Paths must stay inside components. Layout controls share `components/layout/` and dividers share `components/splitter/`. The common root.zut, attributes.zut and rows.js stay directly under components.

The compiler collects dependencies of used templates including default instances and deferred panels. Repeated instances share a single copy per path and theme. The host combines adjacent base sheets for WKE. Target stable component classes such as `.zui-gridcell`, not a bare td selector or a translated accessibility label.

### Choose the file to edit

- Change shared grid header geometry in `components/gridbox/gridbox.css`. Draw a Win98 bevel in `gridbox.win98.css`.
- See [tabstrip.modern.css](bin/zionjs/components/tabstrip/tabstrip.modern.css) and [panel.modern.css](bin/zionjs/components/panel/panel.modern.css) for the Modern tab seam. The 32 px selected tab extends 1 px beyond its 31 px strip to cover the top panel rule. The border stays visible outside the selection.
- Application styles may color a business state such as `.managed`. Arrange actions with an `hlayout` inside the row rather than positioning a specific application button in framework CSS.

## 3. Add a theme

Create `bin/zionjs/themes/ink.css` for document-wide defaults.

```css
body.ink {
  background: #eef7f5;
  color: #153d38;
  font: 13px/1.4 "Segoe UI", sans-serif;
}
```

For a custom primary button, add this line to `components/pushbutton/pushbutton.zut`.

```xml
<style for="pushbutton" theme="ink" src="pushbutton.ink.css"/>
```

Save the override next to it as `pushbutton.ink.css`.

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

Ship the component CSS with its ZUT. Adding only `ink.css` to themes does not load a button override.

## 4. Test the result

Drop the following XML file onto an open tests.exe window.

```xml
<window title="Ink" theme="ink" size="480x320" buttons="close">
  <hlayout padding="16" spacing="8">
    <pushbutton>Cancel</pushbutton>
    <pushbutton class="primary">Save</pushbutton>
  </hlayout>
</window>
```

Read the name with `ZUI.theme()` or switch with `ZUI.theme("modern")`. The host loads the complete selected set before replacing the theme and reflowing. A component with no matching override retains its base style. A declared file that cannot load causes the switch to fail without replacing the previous theme.

Reopening reads external CSS even on an HTML cache hit. Verify hover, focus, long text, resizing and selected tabs in WKE. The Modern tab has a blue top edge and joins the panel without a bottom divider.
