**组件模板定义了从组件到 HTML 的转换规则。** 先看一个真实的小模板，对照它认识模板语法，再逐项展开，最后集中列出注意事项。

## 1. 从 counter 模板开始

这是[计数器示例](examples/counter/)里的 `counter.zut`。窗口 XML 中的 `<counter id="add" height="32">+1</counter>` 就是靠它变成界面上的 +1 按钮：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      {{ children() }}
    </button>
  </template>
</zui>
```

从外向内读这个文件：

- `<zui>` 是文件根节点；同一个 `.zut` 文件可以并列写多个 `<template>`。
- `<template name="counter">` 表示窗口里所有 `<counter>` 标签都用这段 HTML 替换。通常模板名与 `.zut` 文件名一致。
- 中间是模板要生成的 HTML：这里是一个 `<button>`。
- `@{attributes}` 把调用方写的通用属性（如 `id="add"`、`height="32"`）转发到按钮上。
- `{{ children() }}` 把调用标签之间的内容（这里是 `+1`）插入进来。

因此 `<counter id="add" height="32">+1</counter>` 会生成 `<button type="button" id="add" height="32">+1</button>`。下面先把模板里会用到的语法列成一张表，再逐项说明，最后集中列出注意事项。

### 模板语法速览

| 语法 | 作用 | 详见 |
| --- | --- | --- |
| `<template name="x">` | 声明标签 `x` 对应的 HTML 模板 | 第 2 节 |
| `#{expr}` | 在编译期计算 Lua 表达式并输出转义后的文本 | 第 3 节 |
| `?{expr}` | 属性值内使用：条件不成立时省略这个属性 | 第 4 节 |
| `if="?{expr}"` | 条件不成立时跳过整个元素及子树 | 第 4 节 |
| `@{attributes}` | 转发调用方的通用属性 | counter 用到；第 9 节 |
| `@{name}` | 插入另一个模板片段 | 第 5 节 |
| `{{ code }}` / `{% code %}` | 执行 Lua 语句（不直接输出） | 第 6 节及文末补充 |
| `children()` / `text()` | 按原顺序插入调用方子节点 / 只取直接文本 | counter 用到；第 6 节 |
| `@{root}`、`eval:` / `attr:` / `call:` | 标记行为根元素，并在运行时求值绑定 | 第 10 节与[动态属性与绑定](bindings.html) |
| `override="true"` / `<html:tag>` | 覆盖原生 HTML 标签 / 跳过覆盖 | 第 8 节 |

## 2. 定义一个组件，在 XML 中使用它

下面改用 `notice` 模板，从固定文字开始，逐项验证上面表格里的语法。

### 第一步：写模板

新建 `app/components/notice.zut`。文件使用 UTF-8 编码，唯一根节点是 `<zui>`。文件中要有与文件同名的模板，例如 `notice.zut` 包含 `name="notice"`。私有模板也可以排在它前面。`template` 里面写要生成的 HTML。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="notice">
    <strong>已保存</strong>
  </template>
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
  <template name="notice">
    <strong>#{message}</strong>
  </template>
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

接下来的片段都写在 `notice.zut` 的 `<template>` 正文内。保留 XML 声明、`<zui>` 和 `<template name="notice">`。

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
<div @{attributes}>
  {{ children() }}
</div>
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
  <template name="select" override="true">
    <section><select @{attributes}>
      {{ children() }}
    </select></section>
  </template>
</zui>
```

窗口 XML 里的 `<select>` 会使用这份模板。如果某处仍需要原生元素，可以写 `<html:select>`。模板输出的 HTML 不会再次编译，所以模板内部的 `select` 不会递归调用自己。覆盖范围限于加载该目录的窗口。

## 9. @{attributes} 转发通用属性

`@{attributes}` 引用 [attributes.zut](attributes.html)。把它放在要接收通用属性的 HTML 元素上。例如 `<pushbutton id="save" width="96" command="save">Save</pushbutton>` 会生成按钮。`id` 和 `width` 由此片段输出。`command` 由按钮模板显式转换成 `invoke`。

```xml
<pushbutton id="save" width="96" command="save" tooltip="Save">Save</pushbutton>
```

生成的 HTML

```html
<button type="button" zui-init="pushbutton" id="save" class="zui-pushbutton" width="96" tooltip="Save"
            invoke="save">Save</button>
```

### 哪些属性会被转发

- 标识和样式包括 `id`、`name`、`class`、`tooltip`。
- 尺寸与方向包括 `width`、`height`、`axis`、`align`、`minimum`、`share`。
- 排版包括 `spacing`、`padding`、`inset`、`distribute`、`columns`、`column-width`、`column-gap`、`row-gap`、`scroll`。

普通组件按这份清单转发。框架组件通常会给 class 加上组件类名，自行管理 class 的模板可以关闭这一步。覆盖原生标签的模板通过此片段转发全部普通属性。辅助函数 `attribute(key, value)` 负责分隔空格和转义，省略 Lua 的 nil 和 false。字符串 `"false"` 会保留。组件自己的属性要在模板里单独处理。

### 两个片段可以放在不同元素上

```html
<label zui-init="checkbox" class="zui-checkbox">
  <input type="checkbox" id="pin">
  <span i18n="Pin"></span>
</label>
```

复选框把 `@{root}` 放在外层 label，把 `@{attributes}` 放在内部 input。写 `<checkbox id="pin" title="Pin"/>` 时，`$("#pin")` 选中输入框，`$("#pin").closest("label").checkbox` 取得组件实例。动态表达式的 `this` 指向外层 label。要取勾选状态可以调用 `$("#pin").closest("label").checkbox.checked()`。

编写新模板时，先决定哪一个元素负责事件、实例和动态属性，再决定 id、宽高等通用属性应该落在哪里。两者相同时，直接写 `<button @{root} @{attributes}>`。

## 10. @{root} 标记根元素与动态绑定

在 ZUT 的起始标签里写 `@{root}`，就指定了组件行为和动态属性落在哪个元素上。它引用 [root.zut](root.html) 里的私有模板。模板在已有元素上写属性，不会增加一层 div。

### 从 XML 到运行时

同一个菜单项可以对不同记录显示不同状态。如果写 `disabled="true"`，模板直接生成禁用状态。如果写 `disabled="eval:data.locked"`，Lua 编译器把这项从普通属性中取出，放进 `context.bindings`。`@{root}` 输出 `disabled-if="eval:data.locked"`。此时没有执行 JavaScript，也没有把字符串写到原生 disabled 上。

```xml
<item title="Run" command="run" disabled="eval:data.locked"/>
```

生成按钮时写入的属性节选

```html
<button type="button" disabled-if="eval:data.locked"
        class="zui-menuitem" invoke="run">…</button>
```

组件需要状态时调用 `ZUI.resolve(dom, "disabled", data, false)`。它读取该节点的 `disabled-if` 并返回求值结果。菜单把结果应用到按钮，每次打开时用当前行重新计算。自定义控件要自己决定读取什么属性、何时读取、如何应用。仅写 `visible="eval:..."` 不会让所有控件自动显隐。

- `dom` 是写了 `@{root}` 的元素。对于菜单项，它是本次打开时克隆出来的按钮。
- `data` 是调用方传来的数据。菜单传当前行，其他组件可能不传，此时为 `undefined`。
- 第四个参数只在没有对应绑定时返回。求值结果为 `false`、`0` 或 `null` 时保留该结果。求值出错会抛出异常，菜单会记录错误并跳过这一项。

### eval: 计算一个 JavaScript 表达式

```xml
<item title="Run" command="run"
      disabled="eval:data &amp;&amp; data.locked"/>
```

`disabled="eval:data &amp;&amp; data.locked"` 在有记录且记录被锁定时禁用按钮。XML 中的 `&amp;&amp;` 到 JavaScript 中就是 `&&`。表达式里的 `this` 是根元素，`data` 是本次传入的记录。可以组合判断，例如 `eval:this.checked && data && data.editable`。写入 XML 时还要将小于号写成 `&lt;`。

框架按表达式文本缓存函数，每次调用都会重新计算。显式写 `data.locked`，裸写 `locked` 可能读到同名全局变量。`eval:` 使用当前 WKE 能执行的 JavaScript，仅加载可信模板，外部数据通过参数传入。

### call: 调用具名函数

```xml
<item title="Pin" command="pin" checked="call:isPinned">
  <script embed="true"><![CDATA[
    function isPinned(dom, data) {
        return !!data && data.pinned === true;
    }
  ]]></script>
</item>
```

`checked="call:isPinned"` 只写函数名，不写括号或对象路径。组件调用 `ZUI.resolve` 时，框架按 `isPinned(dom, data)` 传参，函数内 `this === dom`。复杂条件可写在当前声明的直接子节点 `<script embed="true">` 中。`@{root}` 把脚本和作用域编号保存为 `zui-embed` 和 `zui-scope`。

查找顺序是当前声明的内嵌函数、当前窗口的同名全局函数。两个菜单项可以分别定义 `isPinned`。局部函数返回假或抛错时不会再尝试全局函数。内嵌作用域按声明缓存，同一菜单项的多份克隆会共用它。行状态应从 data 读取。

### attr: 读取当前根元素的 HTML 属性

```xml
<item title="Run" command="run" visible="attr:invoke"/>
```

`visible="attr:invoke"` 读取按钮上的 `invoke`。例如模板把 `command="run"` 输出成 `invoke="run"`，读取结果是字符串 `"run"`，菜单据此显示该项。属性不存在返回 `null`。字符串 `"false"` 仍为真值，如需布尔判断应显式比较。

`attr:value` 读取 HTML 属性，`eval:this.value` 读取输入框当前值。输入后两者可能不同。要读同一控件的实时勾选状态，可在 input 根上用 `eval:this.checked`。

### 实测示例：同一菜单，两条记录

把以下两个文件保存到同一目录。先保存 `jobs.xml`。

```xml
<window title="Jobs" buttons="close" size="480x320">
  <listbox id="jobs">
    <item><span field="name"/></item>
    <menubox>
      <item title="Run" command="run"
            visible="attr:invoke"
            disabled="eval:data &amp;&amp; data.locked"
            checked="call:isPinned">
        <script embed="true"><![CDATA[
          function isPinned(dom, data) {
              return !!data && data.pinned === true;
          }
        ]]></script>
      </item>
    </menubox>
  </listbox>
  <script src="jobs.js"/>
</window>
```

再保存 `jobs.js`，把 XML 拖入 `tests.exe` 窗口。

```js
ZionJS.ready(function () {
    $listbox("#jobs").rows([
        {name: "Atlas", locked: false, pinned: true},
        {name: "Boreal", locked: true, pinned: false}
    ], {
        choose: function (action, row) {
            ZionJS.log(action + " " + row.name);
        }
    });
});
```

右击 Atlas 时，Run 可用且打勾。点它会记录 `run Atlas`。右击 Boreal 时，Run 禁用且没有勾。两次均显示 Run，因为两个按钮的 `invoke` 都是 `run`。按 Atlas、Boreal、Atlas 的顺序打开，可以看到条件每次都重新求值。

检查生成的菜单按钮，可看到 `visible-if="attr:invoke"`、`disabled-if="eval:data &amp;&amp; data.locked"` 和 `checked-if="call:isPinned"`。业务 XML 只写原属性名，`-if` 由模板生成。`#{...}`、`?{...}` 和 `if="?{...}"` 在生成 HTML 时由 Lua 处理，适合那时就能确定的内容。

### 从静态模板到交互组件

到这里，模板已经能生成完整的 HTML。需要响应用户操作时，在根元素写 `@{root}`，再由组件脚本登记行为。下一章[定义组件与运行时](components.html) 用两个按钮演示模块共享、实例状态、事件和公开接口。先用下面的方法核对生成结果。

## 11. 检查生成的 HTML

调用 `zionjsParseTemplateFile("app/app.xml")` 可以不打开窗口就查看生成的文档。失败时用 `zionjsGetLastError()` 查看原因。字符串解析接口没有应用目录，使用本地组件时要选文件接口。

正常启动时，ZionJS 在 XML 旁缓存生成的 HTML。需要改界面时请编辑 XML 或 ZUT 源文件。拖放预览只在内存中生成文档。内联脚本、样式正文和事件属性保留原文。应用 XML 的脚本中出现特殊字符时可用 CDATA 包裹。

## 模板定义与默认实例

例如 `menubox.zut` 声明共用浮层 `menu`，`editbox.zut` 用 `menubox`、`item` 和 `separator` 声明 `editmenu`。右键打开编辑菜单时，组件根据选区和只读状态计算可用项。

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

## 模板规则总表

| 语法或概念 | 阶段 | 含义 | 边界 |
| --- | --- | --- | --- |
| `<template name="x">` / `<script for="x" src="x.js"/>` | 文件结构 | 声明标签 `x` 的 HTML 规则与行为模块；`<zui>` 下普通 `<script>` 按原文内联执行 | 私有模板写 `private="true"`；主模板名与 `.zut` 文件名一致 |
| `#{expr}` | 编译期（Lua） | 计算 Lua 表达式并输出 HTML 转义文本 | XML 属性值为字符串，需要时先转换；输出不再编译 |
| `?{expr}` | 编译期（Lua） | 属性值内使用：`false`/`nil` 时省略该属性 | 必须占满整个属性值；`0` 和空串会保留 |
| `if="?{expr}"` | 编译期（Lua） | 决定包含或跳过整个元素及子树 | 条件被消费；比较运算符按 XML 规则转义 |
| `@{name}` | 编译期（Lua） | 插入另一个模板的输出 | 循环引用报错；内置模板名不带 `zui-` 前缀 |
| `{{ code }}` / `{% code %}` | 编译期（Lua） | 执行 Lua 语句，不输出返回值 | 独立成行可避免多余空白；起止符配对 |
| `children()` / `text()` | 编译期（Lua） | 按原顺序输出子节点 / 只读取直接文本 | 子节点是调用方 XML 的原文，不再编译 |
| `@{attributes}` | 编译期 → 根元素 | 把通用属性片段转发到元素 | 起始标签前留空格；放在 id/尺寸应落入的元素上 |
| `@{root}` | 编译期 → 运行时 | 标记负责实例状态、事件与动态绑定的元素 | 通常与 `@{attributes}` 放在同一元素 |
| `eval:` / `attr:` / `call:` | 运行时（组件） | 由 `ZUI.resolve(dom, name, data, fallback)` 解析的延后决策 | 组件决定何时解析、应用到哪个属性；表达式属于可信代码 |
| `override="true"` / `<html:tag>` | 编译期 | 对加载该目录的窗口覆盖原生标签 / 跳过覆盖 | 模板生成的输出不会再次编译 |
| `children="item:menuitem …"` | 编译期 | 把局部子标签映射到子模板 | 子标签只在直属父组件内有效 |
| `includedBy` | 编译期（Lua） | 直接引用当前模板的模板名 | XML 子节点与默认实例读到 `nil` |

运行时绑定的细节与示例见[动态属性与绑定](bindings.html)；模板生成 HTML 后的行为、状态与公开接口见[组件与业务接入](components.html)。

## 注意事项：ZUT 正文按原文读取

ZUT 采用 XML 外壳。`<zui>` 直属的 `<template>` 和非自闭合 `<script>` 的正文可以直接写 HTML、Lua 或 JavaScript。ZionJS 先保护这两个区域的原文，再让 pugixml 读取外层结构。无需手写 CDATA。通用 XML 工具直接读取整个 .zut 时可能报错。

- Lua 语句块单独成行，例如把 `{{ children() }}` 放在起始标签与结束标签之间的一行。标签和语句块之间用于排版的缩进不会变成额外文字。需要显式间隔时，可以写 HTML 实体 `&nbsp;`。
- 模板内直接写 `{{ if n < 3 then }}`，脚本内可以写 `a < b && ready`。实体也按原文保留。例如要让 HTML 显示一个 &，在模板 HTML 中写 `&amp;`。正文中的 `]]>` 会自动处理。
- 每个正文以对应的 `</template>` 或 `</script>` 结尾。结束标记是保留分隔符，字符串中也不要直接写出它。JavaScript 可以写 `"</" + "script>"`。同一文件可以并列声明多个模板。模板内可以使用其他组件标签，不能再嵌套 `<template>` 声明。
- 模板里面的 HTML、CSS 和页面脚本整体保留。`<script for="counter" src="counter.js"/>` 仍按外层 XML 读取。
- 起始标签的属性、默认实例和应用的 `app.xml` 仍按 XML 解析。例如在 XML 属性里写 `a &amp;&amp; b`，在应用 XML 的内联脚本中可用 CDATA。这里的原文规则只适用于 .zut。
