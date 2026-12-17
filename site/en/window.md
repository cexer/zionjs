## Frame and theme

- `buttons="min|max|close"` shows all three buttons. Use any subset, such as `buttons="close"`. Omit buttons or set it to an empty string for a panel without a title bar.
- `draggable` defaults to true. A panel reserves an 8 px drag strip at the top. Set false to remove the strip and turn off title dragging.
- `resizable` defaults to true. Set false to disable border resizing. Maximizing is controlled separately by max.
- `icon="gallery.png"` resolves a local .png or .ico beside the XML, up to 1 MiB. Empty means no custom icon.
- `theme="win98"` is the default. Use `theme="winxp"` for Windows XP or `theme="default"` for Modern, or call `ZionJS.theme("default")` after loading.

```xml
<zui-window theme="default" draggable="true" resizable="false" buttons="">
  <zui-label>Drag the top strip. Alt+F4 closes this panel.</zui-label>
</zui-window>
```
