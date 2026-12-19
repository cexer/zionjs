**模板负责把一个组件标签变成 HTML。** 这一章继续用 counter，从最小模板开始，一步步加上条件、每实例自己的状态和动态属性绑定。完整的语法清单和边界规则在[模板语法参考](template-syntax.html)。

## 1. 从最小 counter 模板开始

快速开始里的 `counter.zut` 已经是完整模板：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      #{message}
    </button>
  </template>
</zui>
```

`<zui>` 是文件根节点；`<template name="counter">` 表示窗口里每个 `<counter>` 标签都生成这个 `<button>`。`#{message}` 在编译模板时求值，把 XML 里写的 `message="+1"` 放进按钮文字；`@{attributes}` 把调用方的 `id`、`height` 等通用属性转发到按钮上。XML 里的 `<counter id="add" height="32" message="+1"/>` 会生成 `<button type="button" id="add" height="32">+1</button>`。

<!-- COUNTER_SHOT -->

## 2. 加条件属性、默认值和可选元素

给 counter 增加一个悬停提示 `hint` 和一个可选徽标 `badge`。把 `counter.zut` 改成：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes} title="?{hint}">
      {{ local caption = message or "Count" }}
      <span>#{caption}</span>
      <em if="?{badge}" class="zui-counter-badge">#{badge}</em>
    </button>
  </template>
</zui>
```

在窗口中使用：

```xml
<window title="Counter" buttons="close" size="360x130" min="320x120">
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1" hint="Add one" badge="new"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

这里演示了三种模板机制。`title="?{hint}"` 在 Lua 得到 `nil` 或 `false` 时省略整个属性；如果传了 `hint="Add one"`，就输出 `title="Add one"`。`{{ local caption = message or "Count" }}` 是一段 Lua 语句，它定义变量但不直接输出内容。`#{caption}` 把变量转义后写入页面；`if="?{badge}"` 则决定整个 `<em>` 元素是否生成，不传 `badge` 时这个元素连同内容都不存在。`?{...}` 必须占满整个属性值，只有 `false` 和 `nil` 会省略；数字 `0` 和空字符串都会保留。

## 3. 给每个实例加自己的状态

只靠模板生成的是静态 HTML。要让每个 counter 独立计数，需要组件脚本和根元素标记。把 `counter.zut` 改成：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="counter.js"/>

  <template name="counter">
    <button type="button" @{root} @{attributes} start="#{start or '0'}" max="#{max or 0}" title="?{hint}">
      {{ local caption = message or "Count" }}
      <span>#{caption}</span> <strong></strong>
    </button>
  </template>
</zui>
```

`<script for="counter" src="counter.js"/>` 表示页面使用 `counter` 模板时加载同目录下的 `counter.js`。模板里的 `@{root}` 标记组件挂载、事件和动态绑定所在的那个元素；`@{attributes}` 仍然负责转发通用属性；`start` 和 `max` 是组件自己的参数，需要在模板里显式输出。`<strong></strong>` 留给脚本显示当前数字。

把下面的代码保存为 `app/components/counter/counter.js`：

```js
ZUI.install(function () {
    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $value = $button.find("strong");
            var count = Number($button.attr("start")) || 0;

            function show() {
                $value.text(count);
            }

            $button.on("click.counter", function () {
                count++;
                show();
                ZUI.notify(dom, "counted", count);
            });
            show();

            return {
                value: function () { return count; },
                reset: function () { count = 0; show(); }
            };
        },
        unmount: function (dom) {
            $(dom).off(".counter");
        }
    });
});
```

保存窗口 XML 为 `app/app.xml`，放两个 `counter`：

```xml
<window title="Counters" buttons="close" size="420x170" min="320x140">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <hlayout spacing="8">
      <counter id="a" height="32" message="A" start="2"/>
      <counter id="b" height="32" message="B" start="10"/>
    </hlayout>
    <static id="total">a = 2, b = 10</static>
  </vlayout>
</window>
```

再保存页面脚本 `app/app.js`：

```js
ZionJS.ready(function () {
    $("#a, #b").on("counted.counter", function () {
        $("#total").text("a = " + $counter("#a").value() + ", b = " + $counter("#b").value());
    });
});
```

每个 `<counter>` 都会单独执行一次 `mount`，闭包里的 `count` 只属于这个实例：点击 A 只会改变 A 的数字，B 保持 10。`mount` 返回的对象成为实例的公开接口，页面上可以用 `$counter("#a")` 或 `$("#a").counter` 取得同一个对象，调用 `.value()` 或 `.reset()`；`.dom` 是框架自动附加的根节点 jQuery 对象。`ZUI.notify(dom, "counted", count)` 发出会冒泡的 DOM 事件，页面脚本用普通 jQuery 监听即可；事件里携带的数字来自实例本身，而不是从按钮文字反推。

## 4. 加上动态属性与绑定

有时某个属性不能由模板写死，要等到运行时根据当前实例状态决定。比如计数器到达上限后禁用按钮。先在调用方 XML 里给实例加两个属性：`max="3"` 是上限，`disabled="eval:data.maxed"` 是一条动态绑定：

```xml
<window title="Counters" buttons="close" size="420x170" min="320x140">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <hlayout spacing="8">
      <counter id="a" height="32" message="A" start="2" max="3"
               disabled="eval:data.maxed"/>
      <counter id="b" height="32" message="B" start="10"/>
    </hlayout>
    <static id="total">a = 2, b = 10</static>
  </vlayout>
</window>
```

模板里已经显式输出 `max`，也不用改 `disabled` 的写法，只要根元素带 `@{root}`。编译器看到 `eval:` 开头的属性时不会把它直接写到 HTML 的 `disabled` 上，而是记录为绑定；`root.zut` 会把 `disabled-if="eval:data.maxed"` 写到根元素上。真正决定何时求值、把结果用在哪里的，是组件自己的脚本。把 `counter.js` 改成：

```js
ZUI.install(function () {
    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $value = $button.find("strong");
            var count = Number($button.attr("start")) || 0;
            var max = Number($button.attr("max")) || 0;

            function apply() {
                $value.text(count);
                $button.prop("disabled",
                    !!ZUI.resolve(dom, "disabled", {maxed: max > 0 && count >= max}, false));
            }

            $button.on("click.counter", function () {
                count++;
                apply();
                ZUI.notify(dom, "counted", count);
            });
            apply();

            return {
                value: function () { return count; },
                reset: function () { count = 0; apply(); }
            };
        },
        unmount: function (dom) {
            $(dom).off(".counter");
        }
    });
});
```

`ZUI.resolve(dom, "disabled", data, false)` 读取根元素上的 `disabled-if` 绑定，用 `data = {maxed: max > 0 && count >= max}` 求值；`maxed` 为真时按钮被禁用。第四个参数 `false` 是找不到绑定时返回值，求值结果本身（包括 `false`、`0`、`null`）不会被替换。A 从 2 开始，上限 3：点一次变成 3 并禁用；B 没有 `max`，仍然可以一直加。绑定表达式里的 `this` 是根元素，`data` 是调用方传入的记录；写 `data.maxed` 而不是裸写变量名，表达式属于可信代码，不要把业务数据拼进表达式文本。`eval:` 之外还有 `attr:`（读取根元素现成的 HTML 属性）和 `call:`（调用内嵌或全局具名函数），完整写法与示例见[模板语法参考](template-syntax.html#runtime-bindings)。

## 5. 检查生成的 HTML

想在不显示窗口的情况下确认模板输出，可以调用 `zionjsParseTemplateFile("app/app.xml")`，失败时用 `zionjsGetLastError()` 查看原因。正常运行时 ZionJS 在 XML 旁缓存生成的 HTML；修改界面请编辑 XML 或 ZUT 源文件，不要改缓存。预览模式只在内存中生成，不写磁盘缓存。

模板生成 HTML 后如何挂载、更新和清理实例，继续看[在业务中接入组件](components.html)；所有模板语法的完整条目见[模板语法参考](template-syntax.html)。
