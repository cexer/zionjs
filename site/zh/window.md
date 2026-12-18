## 窗口和内容区

`window.zut` 先定义私有的 `titlebar`，再定义 `window`。窗口负责边框。内部 `vlayout` 把标题栏或拖动带放在顶部，让无边框 `panel` 填满剩余空间。窗口和内容面板都没有排列方向。

在内容区放多个控件时，显式选择布局。下面的窗口使用水平布局，左侧是带标签页边框的面板，右侧是默认无边框面板。`border="true"` 的立体效果由 Win98 主题提供。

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

## 窗口边框与主题

- `buttons="min|max|close"` 显示三个系统按钮。可以只写其中一部分，如 `buttons="close"`。省略或写空字符串时显示无标题栏面板。
- `draggable` 默认开启。无标题栏时在顶部预留 8 像素拖动带。设为 false 后移除拖动带并关闭标题拖动。
- `resizable` 默认开启。设为 false 禁用边框缩放，最大化由 max 按钮独立控制。
- `icon="gallery.png"` 相对 XML 读取本地 .png 或 .ico，最大 1 MiB。空值表示不设置自定义图标。
- `theme="win98"` 为默认主题，`theme="winxp"` 选择 Windows XP，`theme="default"` 选择现代主题。运行时也可调用 `ZUI.theme("default")`。

```xml
<window theme="default" draggable="true" resizable="false" buttons="">
  <static>拖动顶部移动面板，按 Alt+F4 关闭。</static>
</window>
```
