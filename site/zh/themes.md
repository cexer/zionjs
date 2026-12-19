**主题是数据驱动的 CSS，而不是模板里的条件分支。** 同一份文档标记只需切换主题名，就能以 Win98、Windows XP（Luna 蓝色）或现代主题渲染。每个组件在 `.zut` 旁维护自己的基础结构样式和各主题覆盖；公共主题文件负责文档配色、字体和滚动条。

<!-- GALLERY_PREVIEW -->

## 1. 概念：三层样式模型

修改任何 CSS 前，先明确每一层负责什么。

| 层 | 文件 | 负责 | 常见修改 |
| --- | --- | --- | --- |
| **重置与布局** | [ui.css](bin/zionjs/ui.css) | 盒模型、字体继承、隐藏规则和基础文档 | 很少改，属于框架层 |
| **组件基础样式** | 例如 [gridbox.css](bin/zionjs/components/gridbox/gridbox.css) | 所有主题共用的结构与交互状态 | 修正几何或通用状态 |
| **主题公共样式** | `bin/zionjs/themes/win98.css`、`winxp.css`、`modern.css`（或自定义 `name.css`） | 文档配色、字体、滚动条 | 新建主题或调整内置主题基调 |
| **组件主题覆盖** | 例如 `gridbox.win98.css`、`pushbutton.modern.css` | 某组件在某主题下的皮肤 | 画立体边、页签拼接、按钮皮肤 |
| **应用样式** | 你自己的 CSS | 业务状态，如 `.managed`、`.primary` | 在不改框架文件的前提下表达业务强调 |

级联顺序固定：重置 → 组件基础样式 → 当前主题公共样式 → 当前主题的组件覆盖 → 应用样式。同等优先级下后写的规则生效，所以应使用 `.zui-gridcell` 等稳定组件类，不要用裸 `td` 或翻译后的文案定位。某组件没有当前主题的覆盖时自动保留基础样式。

内置主题名：省略 `theme`（或写 `theme="win98"`）是 **Win98**；`theme="winxp"` 是 **Windows XP（Luna 蓝色）**；`theme="modern"` 是**现代主题**。主题名只能包含字母、数字、连字符和下划线，并对应 `bin/zionjs/themes/<name>.css`。把 CSS 放进 themes 目录并重启后即可选择；但组件覆盖仍要在组件旁显式声明才会加载。

## 2. 机制：在组件里声明资源

组件不会自动猜测样式文件。它的 `.zut` 要在根节点、模板之前显式声明全部依赖。以下摘自 [gridbox.zut](bin/zionjs/components/gridbox/gridbox.zut)：

```xml
<style for="gridbox" src="gridbox.css"/>
<style for="gridbox" theme="win98" src="gridbox.win98.css"/>
<style for="gridbox" theme="winxp" src="gridbox.winxp.css"/>
<style for="gridbox" theme="modern" src="gridbox.modern.css"/>
```

规则：

- `for` 指定所属模板；省略 `theme` 表示所有主题都加载，写了 `theme` 只在该主题激活时加载。
- 组件样式必须使用外部文件；编译器只加载显式声明，不推导路径，也不改写选择器。窗口 XML 仍可使用内联样式。
- 路径相对声明它的 ZUT 解析，且不能越出 `components/`。公共布局文件放在 `components/layout/`，分隔条在 `components/splitter/`；`root.zut`、`attributes.zut` 和 `rows.js` 留在 components 根目录。
- 编译器收集实际用到的模板依赖（包含默认实例和懒准备的页签面板）；同一路径和主题的多个实例只保留一份，送入 WKE 前合并相邻基础样式。
- 按影响范围选文件：共享几何改组件基础文件；Win98 立体边改 `gridbox.win98.css`；业务高亮放应用 CSS。
- 现代主题的页签衔接可参考 [tabstrip.modern.css](bin/zionjs/components/tabstrip/tabstrip.modern.css) 与 [panel.modern.css](bin/zionjs/components/panel/panel.modern.css)：横排区域高 31 px，选中页签高 32 px，向上覆盖面板顶边 1 px，同时让选区外的边框保持可见。

## 3. 从零创建自定义主题

创建 `bin/zionjs/themes/ink.css`，定义文档公共外观：

```css
body.ink {
  background: #eef7f5;
  color: #153d38;
  font: 13px/1.4 "Segoe UI", sans-serif;
}
```

需要单独定制主按钮时，在 `components/pushbutton/pushbutton.zut` 中声明一行：

```xml
<style for="pushbutton" theme="ink" src="pushbutton.ink.css"/>
```

在同目录保存覆盖文件 `pushbutton.ink.css`（`.primary` 类来自下方窗口标记）：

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

保存后还要把组件 CSS 随 ZUT 一起交付。只把 `ink.css` 放进 themes 目录，主按钮不会自动加载额外样式。

## 4. 预览、切换与验证

将以下 XML 拖入已打开的 `tests.exe` 窗口：

```xml
<window title="Ink" theme="ink" size="480x320" buttons="close">
  <hlayout padding="16" spacing="8">
    <pushbutton>Cancel</pushbutton>
    <pushbutton class="primary">Save</pushbutton>
  </hlayout>
</window>
```

用 `ZUI.theme()` 读取当前名称，或运行时调用 `ZUI.theme("modern")` 切换。宿主一次加载完整的样式集合（公共主题文件及匹配的组件覆盖），整体替换后再重新布局；没有对应覆盖的组件保留基础样式。如果声明的文件缺失或加载失败，切换会抛错并保留原主题。详见 [`ZUI.theme` 参考](javascript.html#ZUI.theme)。

重新打开窗口时即使命中 HTML 缓存，也会重新读取外部 CSS，因此修改 CSS 不需要清缓存。真实 WKE 中的验证清单：

- 用鼠标和键盘检查 hover、focus-visible、disabled 状态。
- 检查长标签、缩放到最小窗口和可滚动区域。
- 逐一选择页签，确认页签与面板的衔接、边框和底色正确。
- 切离自定义主题再切回：组件覆盖应被移除并恢复，控件节点不重建。

现代主题选中页签顶部为蓝色，下方直接连接内容区。如果某条规则在 WKE 中不生效，先检查级联层和选择器优先级，不要急着加 `!important`。
