**一套 ZionJS 主题就是一个 CSS 文件。** 如果要给现有控件换一套外观，只需在 `bin/zionjs/themes/` 里新增一个文件。组件模板、JavaScript 和原生代码都不用改。窗口通过主题名选择这份文件。

## 1. 先选一套基础外观

下面是同一份画廊 XML 在三套主题下的效果。点击主题名，可以逐项对比标题栏、按钮、输入框边线、页签和滚动条。

<!-- GALLERY_PREVIEW -->

- [win98.css](bin/zionjs/themes/win98.css) 使用紧凑控件和立体边框。省略 `theme` 时使用这套主题。
- [winxp.css](bin/zionjs/themes/winxp.css) 使用蓝色标题栏，顶部两个圆角由宿主进行透明合成。
- [default.css](bin/zionjs/themes/default.css) 是现代主题。虽然文件名叫 `default`，省略主题时使用的仍是 Win98。

## 2. 新建 ink.css

下面做一套名为 `ink` 的青绿色主题。在主题目录里把 `default.css` 复制为 `ink.css`，再把以下规则追加到副本末尾。这样没有单独修改的控件也有完整的样式，原来的现代主题保持原样。

```css
body.ink {
    background: #edf5f3;
    color: #173c38;
    font: 13px/1.4 "Segoe UI", "Microsoft YaHei UI", sans-serif;
    border: 1px solid #285f56;
}

.ink .zui-titlebar {
    background: #12584f;
    color: white;
    height: 38px;
    line-height: 38px;
}

.ink fieldset {
    background: white;
    border: 1px solid #afccc5;
    border-radius: 6px;
}
.ink legend { color: #12584f; }

.ink input[type=text], .ink select, .ink textarea {
    background: white;
    color: #173c38;
    border: 1px solid #769e96;
}
.ink input[type=text]:focus, .ink select:focus, .ink textarea:focus {
    outline: 2px solid #287969;
}

.ink button.primary, .ink .zui-tabstrip button.selected {
    background: #126655;
    border: 1px solid #095140;
    color: white;
}
.ink button.primary:hover { background: #187d69; }
.ink button.primary:active { background: #084739; }
.ink button.primary:disabled {
    background: #dbe6e2;
    color: #526963;
    border-color: #bdcec8;
}
```

文件名决定主题名。加载 `ink.css` 后，页面的 `body` 会带有 `ink` 类，因此 `.ink .zui-titlebar` 能选中生成的标题栏。如果从 XP 主题开始，记得把副本里的 `.winxp` 选择器前缀一起改为 `.ink`。

窗口先加载公共 [ui.css](bin/zionjs/ui.css)，再加载一份主题 CSS，最后加载应用样式。切换时会替换当前主题样式表，上一套主题的规则不会保留。若应用样式和主题选择器优先级相同，后加载的应用规则生效。

## 3. 在窗口中预览

把下面的内容保存为 `ink.xml`，运行 `bin/tests.exe`，将文件拖到窗口中。预览使用宿主程序旁的 `zionjs/themes/ink.css`。你会看到青绿色标题栏、白色分组框和绿色的保存按钮。

```xml
<window title="Ink" theme="ink" buttons="min|max|close" size="480x320">
  <vlayout padding="16" spacing="12">
    <groupbox label="Project" axis="vertical" padding="24 12 12" spacing="8">
      <static for="name" height="22">Name</static>
      <editbox id="name" value="Atlas" height="30"/>
    </groupbox>
    <hlayout height="32" spacing="8">
      <pushbutton>Cancel</pushbutton>
      <pushbutton class="primary">Save</pushbutton>
    </hlayout>
  </vlayout>
</window>
```

`theme="ink"` 里填文件名主体。主题名允许英文字母、数字、下划线和连字符。修改 CSS 后保存并重新打开预览即可，不需要清理 HTML 缓存或重新编译 DLL。

## 4. 怎样找到该写的选择器

CSS 匹配的是模板生成的 HTML。打开对应的组件说明页，展开**模板源码**，查看实际生成的元素和类名，再写选择器。

- [pushbutton](button.html) 生成 `button`。用 `button.primary` 单独设置主按钮，可以避免系统按钮跟着变色。
- [editbox](input.html) 的普通单行文本用 `input[type=text]`，多行编辑用 `textarea`，多行只读用 `pre`。
- [gridbox](grid.html) 的表头用 `.zui-gridbox th`，选中行用 `tr.selected td`。
- [menubox](menu.html) 的悬停菜单项用 `.zui-menubox button:hover`，[tabstrip](tabstrip.html) 的当前页签用 `.zui-tabstrip button.selected`。

控件排列和伸缩关系写在 XML 中。颜色、字体、边框和交互状态写在主题里。若改变了标题栏或按钮的高度，还要检查点击区域和文字是否居中。

## 5. 运行时切换

前面的 XML 示例不需要 JavaScript。如果应用提供了主题下拉框，页面就绪后可以在选择事件中调用下面的方法。

```js
ZUI.theme("ink");
```

宿主读取 CSS，更新页面的主题类并重新布局。由应用决定列出哪些主题、是否保存选择。[ZTrayIt](https://github.com/cexer/ztrayit/blob/master/bin/ui/view.js) 演示了按 CSS 文件列出主题的做法。画廊的切换按钮只轮换三套内置主题。

## 6. 在 WKE 中验收

先用 Tab 聚焦编辑框，再悬停、按下保存按钮。给按钮加上 `disabled="true"`，重新预览禁用态。再检查中文、长文本、窄窗口和滚动条。WKE 使用较早的 WebKit，立体边框和渐变可以参考内置主题已经验证的 `-webkit-box-shadow` 与 `-webkit-linear-gradient`。
