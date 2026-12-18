## Window and content area

In `window.zut` the private `titlebar` precedes `window`. The window provides the frame. An internal `vlayout` places the title bar or drag strip above a borderless `panel` that fills the available space. Neither the window nor the content panel chooses a layout direction for application controls.

Choose a layout explicitly to arrange multiple controls. This window uses an `hlayout` with a framed panel on the left and a borderless panel on the right. The Win98 theme gives `border="true"` the same bevel as the tab content area.

```xml
<window title="Panels" buttons="close">
  <hlayout padding="12" spacing="8">
    <panel border="true" padding="8">
      <static>Files</static>
    </panel>
    <panel padding="8">
      <static>Preview</static>
    </panel>
  </hlayout>
</window>
```

## Frame and theme

- `buttons="min|max|close"` shows all three buttons. Use any subset, such as `buttons="close"`. Omit buttons or set it to an empty string for a panel without a title bar.
- `draggable` defaults to true. A panel reserves an 8 px drag strip at the top. Set false to remove the strip and turn off title dragging.
- `resizable` defaults to true. Set false to disable border resizing. Maximizing is controlled separately by max.
- `icon="gallery.png"` resolves a local .png or .ico beside the XML, up to 1 MiB. Empty means no custom icon.
- `theme="win98"` is the default. Use `theme="winxp"` for Windows XP or `theme="default"` for Modern, or call `ZUI.theme("default")` after loading.

```xml
<window theme="default" draggable="true" resizable="false" buttons="">
  <static>Drag the top strip. Alt+F4 closes this panel.</static>
</window>
```
