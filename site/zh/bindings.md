**动态绑定让同一份模板或菜单无需复制标记就能随当前记录变化。** 决定结果的时机有两种：ZUT 把模板编译成 HTML 时（Lua：`#{...}`、`?{...}`、`if="?{...}"`），以及组件在运行时读取条件时。本页系统说明第二种：值以 `eval:`、`attr:` 或 `call:` 开头的属性。

## 为什么需要动态绑定

与行无关的模板无法预先知道某个菜单项是否可用、可见或已勾选。编译器把这类决定从普通 HTML 属性中取出，放进 `context.bindings`，根元素上得到类似 `disabled-if="eval:data.locked"` 的属性。组件在需要时调用 `ZUI.resolve(dom, name, data, fallback)` 读取结果。

- 模板保持静态和共享，具体结果由数据按行、按每次打开决定。
- XML 里的表达式不会在编译时执行；Lua 只记录绑定，JavaScript 只在组件求值时运行。
- 如果属性是普通字符串（例如 `disabled="true"`），模板直接输出 HTML 属性，不涉及运行时求值。

## 三种绑定来源

| 写法 | 作用 | 输入与结果 | 适用场景 |
| --- | --- | --- | --- |
| `eval:表达式` | 执行可信 JavaScript 表达式。 | `data` 是调用方传入的记录，`this` 是根元素；函数按表达式文本缓存。 | 结果依赖记录字段或控件实时状态。 |
| `attr:属性名` | 读取根元素上的 HTML 属性。 | 返回属性字符串，不存在时返回 `null`；字符串 `"false"` 仍为真值。 | 标记里已经带有命令或状态属性（例如 `invoke`）。 |
| `call:函数名` | 先在私有内嵌脚本作用域查找具名函数，再回退窗口全局。 | 以 `fn.call(dom, dom, data)` 调用；只写函数名，不写括号或路径。局部缺失才查全局，局部抛错不重试全局。 | 需要把可复用判断放进直属 `<script embed="true">` 子节点。 |

## 示例：同一菜单的多种状态

列表行里的 `Run` 命令可以对锁定行禁用、只对置顶行打勾，并在按钮带 `invoke` 时显示：

```xml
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
```

模板把 `command="run"` 映射成 `invoke="run"`。`visible="attr:invoke"` 从复制出的按钮读出 `"run"`；`disabled="eval:..."` 读取当前记录；`checked="call:isPinned"` 使用按声明缓存的局部函数。生成的按钮带上 `visible-if`、`disabled-if`、`checked-if` 属性。XML 属性中 `&` 和 `<` 必须按 XML 规则转义（`&amp;&amp;`、`&lt;`）；XML 解码后 JavaScript 才看到表达式。

## 编写安全表达式

- 模板必须可信。`eval:` 使用 `new Function` 编译并在页面中执行 JavaScript，绝不能把业务数据拼成表达式源码。
- 显式写 `data.field`；裸变量会解析到全局对象，通常不是想要的结果。
- 表达式应无副作用且快速返回。组件调用 `ZUI.resolve` 时才重新求值，框架不轮询、不缓存值。
- 使用 WKE 支持的 JavaScript。内嵌运行时面向 ES5，避免旧 WebKit 不支持的新语法与 API。
- 已由模板确定的 HTML 属性用 `attr:`；用户编辑后的实时控件状态用 `eval:this.value` 或 `eval:this.checked`（HTML 属性在编辑后可能过时）。

## 自定义组件要做什么

模板只保存绑定，由所属组件应用。在带 `@{root}`（通常同时带 `@{attributes}`）的根元素上调用：

```js
var locked = !!ZUI.resolve(dom, "disabled", record, false);
```

`dom` 是带 `-if` 属性的元素，`data` 由调用方传入；第四个参数只在没有绑定时返回（`false`、`0`、`null` 都原样保留）。求值失败会抛出包含元素 id/invoke 名称、属性名和表达式的错误。组件可以用同一机制处理 `visible`、`checked`、`selected` 或自己的属性名；仅写 `visible="eval:..."` 不会自动影响所有控件——由每个组件决定读取哪些属性、何时读取、如何应用。

菜单项是内置消费者：每次打开 `menubox` 时用触发行求值，把可见/禁用/勾选状态应用到克隆按钮；求值抛错的菜单项会被跳过并记录日志。双实例状态、共享函数和事件见[组件与业务接入](components.html)；Lua 侧模板决定与 `@{root}` 位置见[模板编写](templates.html)；精确签名见 [`ZUI.resolve`](javascript.html#ZUI.resolve)。
