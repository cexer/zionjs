**组件模板定义了从组件到 HTML 的转换规则。** XML 用标签声明组件，通过属性和子节点传入参数。ZionJS 调用对应的组件模板，并将这些参数传给它。模板中的 Lua 代码根据参数生成该组件实例的 HTML。最后，WKE 将生成的 HTML 渲染成窗口界面。

## 1. 从窗口声明到屏幕画面

**用 XML 声明窗口。** 窗口文件以 `window` 为根节点。窗口内的标签决定使用哪些组件、如何嵌套以及排列顺序。属性可以指定标题或尺寸，子节点可以是文字、原生 HTML 或其他组件。

**用模板定义组件。** 组件模板保存在 `.zut` 文件里。同一种组件可以在窗口中使用多次，每次都复用同一份模板，传入不同的文字或属性。使用框架自带的控件时，只需在 XML 中声明它们。

**由 WKE 显示页面。** ZionJS 把各个组件生成的 HTML 组合成一份完整的文档。WKE 读取文档，建立页面元素树（DOM），应用 CSS 并绘制窗口。页面显示后，JavaScript 可以响应点击或更新文字。

## 2. 定义一个组件，在 XML 中使用它

下面做一条状态提示，让窗口显示加粗的 **已保存**。先把文字写死，看看 XML 中的一个标签怎样变成屏幕上的一行字。

### 第一步：写模板

新建 `app/components/notice.zut`。文件使用 UTF-8 编码，唯一根节点是 `<zui>`。第一个模板的 `name="notice"` 对应文件名 `notice.zut`。`template` 里面写要生成的 HTML。这里用 `CDATA` 包住它，让 XML 解析器把 `<strong>` 当作模板源码交给编译器。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice"><![CDATA[
    <strong>已保存</strong>
  ]]></template>
</zui>
```

### 第二步：在窗口中引用组件

把下面的内容保存为 `app/app.xml`。从文件加载窗口时，ZionJS 会查找 XML 同级的 `components/` 目录。这里写的 `<notice/>` 就是对模板的引用，无需在标签里填写文件路径。

```xml
<window title="项目" buttons="close">
  <notice/>
</window>
```

### 第三步：看生成结果

ZionJS 展开 `<notice/>` 后，得到下面这段 HTML。这里只展示提示本身，省略窗口框架、脚本和样式。

```html
<strong>已保存</strong>
```

运行 `bin\tests.exe`，把 `app.xml` 拖到窗口上。新窗口的标题是 **项目**，正文显示加粗的 **已保存**。拖入的是窗口 XML，旁边的模板会自动加载。只预览可信的文件和模板。

## 3. 让 XML 决定显示什么文字

刚才的模板只能显示“已保存”。如果还想显示“正在保存…”，可以让每个实例通过 `message` 属性传入文字。下面开始学习模板里的第一种写法，`#{expr}`。

**修改模板**，把固定文字换成 `#{message}`。编译器计算花括号里的 Lua 表达式，把结果转义后写入 HTML。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice"><![CDATA[
    <strong>#{message}</strong>
  ]]></template>
</zui>
```

**修改窗口 XML**，给这次使用的组件传入文字。

```xml
<window title="项目" buttons="close">
  <notice message="已保存"/>
</window>
```

结果仍是 `<strong>已保存</strong>`。现在只改 XML，写成 `message="正在保存…"`，同一个模板就会生成 `<strong>正在保存…</strong>`。如果文字中有 `&`，在 XML 里写 `&amp;`，界面上会显示一个 `&`。

## 4. 按条件生成内容

接下来的片段都写在 `notice.zut` 的 `CDATA` 内。保留 XML 声明、`<zui>` 和 `<template name="notice">`。

### 用 ?{expr} 决定是否保留属性

给提示加一个可选的悬停说明。只有调用方传入 `hint` 时才生成 `title` 属性。`?{expr}` 必须占据整个属性值。

```html
<strong title="?{hint}">#{message}</strong>
```

写 `<notice message="已保存" hint="本地副本"/>`，会生成 `<strong title="本地副本">已保存</strong>`。不传 `hint`，就只生成 `<strong>已保存</strong>`。

只有 Lua 的 `false` 和 `nil` 会省略属性。数字零和空字符串都会保留。对于 HTML 布尔属性，可以写 `disabled="?{locked=='true'}"`。XML 传入的是字符串，所以这里显式比较。条件成立时只输出 `disabled`。

### 用 if 决定是否生成整个元素

把条件写在 `if` 上，作用范围就变成整个元素。给提示加一个固定的“状态”标签，观察省略消息后还剩下什么。

```html
<span>状态</span>
<strong if="?{message}">#{message}</strong>
```

写 `<notice/>` 时只剩 `<span>状态</span>`。传入消息时两个元素都会生成。`if` 本身不会出现在 HTML 中，条件不成立时，内部的表达式和子节点也会被跳过。

## 5. 用 @{name} 复用模板片段

调用方可能需要用 `id` 定位控件，或用 `class` 指定样式。`@{name}` 会在当前位置展开指定的模板片段。这里引用框架提供的 `attributes`，它会从当前实例读取通用属性。在标签名或前一个属性与 `@{attributes}` 之间留一个空格。没有可转发的属性时，生成的 HTML 也会省去这个空格。

```html
<strong @{attributes} title="?{hint}">#{message}</strong>
```

传入 `<notice id="state" message="已保存"/>`，结果是 `<strong id="state">已保存</strong>`。`message` 已用于生成文字，不会被转发成 HTML 属性。

## 6. 用 {{ code }} 执行 Lua 语句

代码块可以计算数据，不会自动把结果写到页面上。下面先用 `local` 定义一个变量，再用已经学过的输出表达式显示它。这样没传消息时，也会有一条默认提示。

```html
{{ local caption = message or "正在保存…" }}
<strong>#{caption}</strong>
```

### 按原顺序渲染子节点

如果提示中有需要加粗的文字，可以让调用方提供内容。在模板中用 `{{ children() }}` 指定插入位置。这个函数会直接输出子节点，保留标签前后的文字和顺序。

```html
<div @{attributes}>{{ children() }}</div>
```

写 `<notice>文件 <strong>Atlas</strong> 已保存。</notice>`，会得到 `<div>文件 <strong>Atlas</strong> 已保存。</div>`。如果只需要直接文本，不需要嵌套标签，再用 `text()`。

### 重复生成提示

如果需要多条带编号的提示，在元素前开始循环，在元素后结束。`count` 是 XML 传入的字符串，先用 `tonumber` 转成数字。

```html
{{ for i = 1, tonumber(count) or 1 do }}
  <div>#{i}. #{message}</div>
{{ end }}
```

`<notice count="2" message="已保存"/>` 会显示两行，分别是 **1. 已保存** 和 **2. 已保存**。

## 7. 混写原生 HTML 和框架组件

原生 HTML 标签保留本来的含义，组件标签通过模板展开。二者可以在同一个元素中穿插，顺序由 XML 决定。窗口文件仍要符合 XML 语法，属性值加引号，标签要闭合。

```xml
<window title="项目" buttons="close">
  <vlayout padding="12" spacing="8">
    <div>选择一个 <strong>格式</strong></div>
    <dropbox height="28">
      <item value="png">PNG</item>
      <item value="jpg">JPEG</item>
    </dropbox>
    <pushbutton height="30">保存</pushbutton>
  </vlayout>
</window>
```

`item` 的含义取决于直接父组件。在 [dropbox](select.html) 下它是一个下拉选项，在 [listbox](listbox.html) 下它定义可重复的行模板，在 [menubox](menu.html) 下它是一条菜单命令。表格的 `column` 和 `row` 同属 [gridbox](grid.html)，`cell` 放在 `row` 下。`tab` 放在 [tabstrip](tabstrip.html) 下。

这个窗口用 [vlayout](vlayout.html) 从上到下排列控件。需要左右并排时用 [hlayout](hlayout.html)，按可用宽度换行时用 [tilelayout](tilelayout.html)，需要约束多个控件的尺寸关系时用 [autolayout](autolayout.html)。

## 8. 进阶：覆盖原生标签

假设应用里的每个原生下拉框都需要相同的外层容器，可以在 `app/components/select.zut` 写下这个定义。`select` 是原生 HTML 标签，因此定义时要显式声明 `override="true"`。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="select" override="true"><![CDATA[
    <section><select @{attributes}>{{ children() }}</select></section>
  ]]></template>
</zui>
```

窗口 XML 里的 `<select>` 会使用这份模板。如果某处仍需要原生元素，可以写 `<html:select>`。模板输出的 HTML 不会再次编译，所以模板内部的 `select` 不会递归调用自己。覆盖范围限于加载该目录的窗口。

### 组件根节点与普通属性

`@{root}` 接收动态属性，`@{attributes}` 接收通用静态属性。两者可以写在同一元素，也可以分开。例如 checkbox 的根是 label，普通属性转给内部 input。动态表达式的 this 指向 label。具体用法见[菜单项的动态属性](menuitem.html)。

`@{root}` 和 `@{attributes}` 都按名称查找普通私有模板。打开 [root.zut](root.html) 可以查看具体规则。模板中的 `context.bindings` 保存当前组件声明的动态属性。`context.scope` 和 `context.script` 仅在存在内嵌脚本时提供。使用 `attribute(key, value)` 输出属性时会自动添加分隔空格并转义值，nil 和 false 会省略。

### 从静态模板到交互组件

到这里，模板已经能生成完整的 HTML。需要响应用户操作时，在根元素写 `@{root}`，再由组件脚本登记行为。下一章[定义组件与运行时](components.html) 用两个按钮演示模块共享、实例状态、事件和公开接口。先用下面的方法核对生成结果。

## 9. 检查生成的 HTML

调用 `zionjsParseTemplateFile("app/app.xml")` 可以不打开窗口就查看生成的文档。失败时用 `zionjsGetLastError()` 查看原因。字符串解析接口没有应用目录，使用本地组件时要选文件接口。

正常启动时，ZionJS 在 XML 旁缓存生成的 HTML。需要改界面时请编辑 XML 或 ZUT 源文件。拖放预览只在内存中生成文档。内联脚本、样式正文和事件属性保留原文。脚本中出现 XML 特殊字符时可以用 CDATA 包裹。

## 模板定义与默认实例

`<zui>` 下的 `<template name="…">` 定义生成 HTML 的规则。与它并列的组件标签声明默认实例。编译器先登记全部模板，再解析实例。每个顶层实例必须有唯一 id，顺序不限。普通组件只需要定义模板。

下面是完整的 `messagebox.zut`。模板只负责结构。两个默认按钮属于 `zui-okcancelbox`，各自的 label 和 command 分别指定译文和返回值。

```xml
<!-- MESSAGEBOX_ZUT -->
```

每个窗口的 `#zui-templates` 保存默认实例和各组页签面板。初始化后容器移出文档树，JS 仍持有节点。`$messagebox()` 取得内置控制器，首次显示时将其根节点放入文档。业务 XML 也可声明自己的[消息框](confirm.html)，自行提供按钮。

### 复合组件如何识别子标签

`menubox.zut` 的主模板声明 `children="item:menuitem separator:menusep"`。冒号左侧是 XML 子标签，右侧是模板名。只写一个名字表示两者同名。私有模板用 `private="true"` 标记，不作为独立控件使用。

- `menubox` 的 `item` 和 `separator` 分别使用 `menuitem` 和 `menusep`。
- `listbox` 和 `dropbox` 的 `item` 分别使用 `listitem` 和 `dropitem`。
- `gridbox` 的 `column` 和 `row` 使用 `gridcol` 和 `gridrow`，行内的 `cell` 使用 `gridcell`。四份模板都放在 `gridbox.zut`。

### 在模板里嵌套组件

模板正文可以直接写 `<pushbutton command="accept"/>`。编译器先登记所有组件名，再解析各模板中的组件标签。文件顺序不影响结果，循环引用会报错。原生 HTML、脚本和样式保留各自的语义。表达式输出的文字不会再次作为模板执行。

嵌套组件使用自己的属性和子节点。例如 `<pushbutton label="button.ok" command="accept"/>` 把翻译键和动作名分别传给按钮。写 `label="#{title}"` 则会先在外层模板中求出 title 的值，再传给内层按钮。

### 判断模板的直接引用方

`includedBy` 是 Lua 模板变量。假设 `window` 通过 `@{titlebar}` 引用标题栏，标题栏中的 `includedBy` 为 `"window"`。如果标题栏又引用另一个模板，后者读到的是 `"titlebar"`。框架模板名不带内部的 `zui-` 前缀。

直接声明的 XML 子节点、独立原型以及 `children()` 渲染的子项都没有引用方，值为 `nil`。XML 父子关系不会设置此变量。

## 补充：Lua 代码块的另一种写法

Lua 代码块也可以写成 `{% code %}`，与 `{{ code }}` 作用完全相同。例如上面的循环可以用 `{% for i = 1, tonumber(count) or 1 do %}` 开始，用 `{% end %}` 结束。每个代码块的起止符应当配对。
