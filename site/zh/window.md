## 窗口边框与主题

- `buttons="min|max|close"` 显示三个系统按钮。可以只写其中一部分，如 `buttons="close"`。省略或写空字符串时显示无标题栏面板。
- `draggable` 默认开启。无标题栏时在顶部预留 8 像素拖动带。设为 false 后移除拖动带并关闭标题拖动。
- `resizable` 默认开启。设为 false 禁用边框缩放，最大化由 max 按钮独立控制。
- `icon="gallery.png"` 相对 XML 读取本地 .png 或 .ico，最大 1 MiB。空值表示不设置自定义图标。
- `theme="win98"` 为默认主题，`theme="winxp"` 选择 Windows XP，`theme="default"` 选择现代主题。运行时也可调用 `ZionJS.theme("default")`。

```xml
<zui-window theme="default" draggable="true" resizable="false" buttons="">
  <zui-label>拖动顶部移动面板，按 Alt+F4 关闭。</zui-label>
</zui-window>
```
