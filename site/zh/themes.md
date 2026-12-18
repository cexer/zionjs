主题负责文档的公共外观，组件负责自己的结构和各主题下的特殊画法。省略 `theme` 使用 Win98。XP 用 `theme="winxp"`，现代主题用 `theme="modern"`。

<!-- GALLERY_PREVIEW -->

## 1. 样式按什么顺序生效

1. [ui.css](bin/zionjs/ui.css) 提供页面尺寸、盒模型、字体继承和隐藏规则。
2. 组件基础样式，例如 [gridbox.css](bin/zionjs/components/gridbox/gridbox.css)，负责结构和基本交互状态。
3. 主题公共样式提供文档配色、字体和滚动条。内置主题在 `bin/zionjs/themes/` 下，分别是 `win98.css`、`winxp.css` 和 `modern.css`。
4. 组件主题样式，例如 [gridbox.win98.css](bin/zionjs/components/gridbox/gridbox.win98.css)，负责该主题下的特殊外观。
5. 应用样式表达业务状态。同等优先级下，后面的规则覆盖前面的规则。

## 2. 在组件里声明依赖

样式声明放在 ZUT 根下、模板前。以下内容摘自 [gridbox.zut](bin/zionjs/components/gridbox/gridbox.zut)。

```xml
<style for="gridbox" src="gridbox.css"/>
<style for="gridbox" theme="win98" src="gridbox.win98.css"/>
<style for="gridbox" theme="winxp" src="gridbox.winxp.css"/>
<style for="gridbox" theme="modern" src="gridbox.modern.css"/>
```

`for` 指定所属模板，省略 `theme` 表示所有主题均生效。组件只支持外部 CSS。只加载显式声明的依赖，框架不推导文件名，也不自动改写选择器。窗口 XML 仍可使用内联样式。

组件资源路径相对当前 ZUT。例如 `../rows.js` 引用上一级共享文件，路径不能越出 components。布局组件共用 `components/layout/`，两个分栏共用 `components/splitter/`。公共的 root.zut、attributes.zut 和 rows.js 直接放在 components 根目录。

编译器收集实际使用的模板依赖，包括默认实例和懒加载页。多个实例按路径和主题去重。宿主在送入 WKE 前合并相邻的组件基础样式表。使用 `.zui-gridcell` 等组件类，不用裸 td 或翻译文案来定位控件。

### 怎么选文件

- 修改所有表格的表头尺寸，用 `components/gridbox/gridbox.css`。只改 Win98 的立体边缘，用 `gridbox.win98.css`。
- 为现代主题调整选中页签，查看 [tabstrip.modern.css](bin/zionjs/components/tabstrip/tabstrip.modern.css) 和 [panel.modern.css](bin/zionjs/components/panel/panel.modern.css)。横排页签区域高 31 px，选中页签高 32 px，用白底覆盖面板顶边的 1 px。未选区域仍能看到边框。
- 应用只为业务状态上色。例如托管行可以用 `.managed`，不要把删除按钮的位置写进框架。用 `hlayout` 声明按钮所在的行。

## 3. 新建主题

创建 `bin/zionjs/themes/ink.css`，定义页面公共外观。

```css
body.ink {
  background: #eef7f5;
  color: #153d38;
  font: 13px/1.4 "Segoe UI", sans-serif;
}
```

需要单独定制主按钮时，在 `components/pushbutton/pushbutton.zut` 内加一条声明。

```xml
<style for="pushbutton" theme="ink" src="pushbutton.ink.css"/>
```

在同目录保存 `pushbutton.ink.css`。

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

保存组件 CSS 后，还需把对应文件随 ZUT 一起交付。只把 `ink.css` 放进 themes 目录，主按钮不会自动加载额外样式。

## 4. 实际预览

将以下 XML 文件拖进已打开的 tests.exe 窗口。

```xml
<window title="Ink" theme="ink" size="480x320" buttons="close">
  <hlayout padding="16" spacing="8">
    <pushbutton>Cancel</pushbutton>
    <pushbutton class="primary">Save</pushbutton>
  </hlayout>
</window>
```

用 `ZUI.theme()` 读当前名称，用 `ZUI.theme("modern")` 切换主题。宿主一次读齐主题公共样式及对应组件样式后再整体替换，随后重新布局。未声明对应样式的组件保留基础外观。已声明但文件加载失败时，切换报错并保留原主题。

命中 HTML 缓存时，重新打开窗口仍会读取外部 CSS。用 WKE 检查悬停、键盘焦点、长文本、缩放与标签选中效果。现代主题选中页签顶部为蓝色，下方直接连接内容区。
