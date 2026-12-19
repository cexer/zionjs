一个组件把结构、行为和公开接口合在一起。ZUT 模板描述 HTML，JavaScript 处理交互，窗口 XML 决定使用位置和参数。只展示固定内容的组件写模板就够了。

## 概念：三层结构与两种生命周期

先把三个容易都叫“组件”的东西分开：

- **模板**写在 `.zut` 的 `<template>` 里，是编译期规则，每份文档编译一次；它决定标签生成什么 DOM 结构，可以使用 `#{...}`、`@{attributes}`、`@{root}` 等语法。
- **组件类型**由组件脚本里的 `ZUI.component(name, definition)` 注册，每份文档注册一次；它编写 `mount`、可选的 `update`/`unmount`，并可在 `ZUI.<name>` 上放所有实例共享的函数。
- **实例**对应窗口里的一个标签，例如 `<counter id="a">`。挂载时创建，卸载时释放；`mount` 闭包中的状态和返回的公开对象只属于这个实例，使用者通过 `$counter("#a")`、`$("#a").counter` 和 `.dom` 访问。

接入业务时要分清两种生命周期：**模块作用域**（`ZUI.install` 回调和 `ZUI.<name>`）属于整份文档，被所有实例共享；**实例作用域**（`mount` 闭包和返回的公开对象）属于单个根节点，直到 `ZUI.unmount` 才释放。页面脚本 `app.js` 是组件实例、DOM 与 C 宿主之间的消费桥。

本指南沿用[编写组件模板](templates.html)里的 counter，先给它补上每实例状态和动态绑定，再从使用者角度查看运行时接口，最后第 6 节说明页面与 C 宿主如何消费组件。

## 快速体验：使用者拿到什么

本例做两个计数按钮。A 从 2 开始，B 从 10 开始。点一下 A，按钮显示 A 3，状态文字显示 `a = 3`，B 仍然是 10。计数和绘制由按钮负责，业务只监听 `counted` 事件。

- `$("#a")` 取得 jQuery 选择集，可以绑定事件、修改样式。
- `$counter("#a")` 和 `$("#a").counter` 取得同一个组件的公开对象。后者是属性，末尾不加括号。
- `$counter("#a").value()` 读取 A 的值。`$("#b").counter.reset()` 只清零 B。
- `$counter("#a").dom` 回到根节点的 jQuery 对象，`.dom[0]` 取得原生节点。

## 1. 定义按钮的结构

在可执行文件旁新建 `app` 目录。将下面的文件保存为 `app/components/counter/counter.zut`。所有文件都用 UTF-8。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="counter.js"/>

  <template name="counter">
    <button type="button" @{root} @{attributes} start="#{start or '0'}" max="#{max or 0}">
      {{ local caption = message or "Count" }}
      <span>#{caption}</span> <strong></strong>
    </button>
  </template>
</zui>
```

ZionJS 用 XML 标签传入的属性调用模板，Lua 执行后生成一个原生按钮。`@{root}` 标记要挂载行为、事件和动态绑定的根元素，`@{attributes}` 转发 id、高度等通用属性。`start` 和 `max` 这两个组件自己的参数由模板显式输出，`message` 经 `#{caption}` 变成按钮标题，`<strong>` 留给脚本显示数字。根节点与接收 id 的元素可以不同，选择组件时要选前者。

`for="counter"` 控制脚本是否随页面加载。`src` 只指定代码来源，组件脚本路径相对 ZUT 文件。两个实例共用一份脚本。内联写法也直接执行脚本，需显式调用 `ZUI.component`。ZUT 直属脚本正文直接写 JS，规则见[模板与 XML](templates.html)。写在窗口 XML 中的业务脚本在初次挂载之后执行。

## 2. 让每个按钮拥有自己的值

保存为 `app/components/counter/counter.js`。先看最外层的 `install`，再看每次挂载执行的 `mount`，最后看它返回了哪些方法。

```js
ZUI.install(function () {
    "use strict";

    function number(value) {
        var n = Number(value);
        return isFinite(n) ? n : 0;
    }

    ZUI.component("counter", {
        mount: function (dom) {
            var $button = $(dom);
            var $output = $button.children("strong");
            var count = number($button.attr("start"));
            var max = number($button.attr("max"));

            function apply() {
                $output.text(count);
                $button.prop("disabled",
                    !!ZUI.resolve(dom, "disabled", {maxed: max > 0 && count >= max}, false));
            }

            function set(next) {
                count = number(next);
                apply();
            }

            function increment() {
                ZUI.counter.clicks++;
                set(count + 1);
                ZUI.notify(dom, "counted", count);
            }

            this.set = set;
            this.setMax = function (next) {
                max = number(next);
                apply();
            };
            this.dispose = function () {
                $button.off("click.counter", increment);
            };

            set(count);
            $button.on("click.counter", increment);

            return {
                value: function () { return count; },
                reset: function () { set(0); }
            };
        },

        update: function (dom, changes) {
            if (changes.start !== undefined) this.set(changes.start);
            if (changes.max !== undefined) this.setMax(changes.max);
        },

        unmount: function (dom) {
            this.dispose();
        }
    });

    ZUI.counter.clicks = 0;
    ZUI.counter.format = function (n) {
        return "[" + n + "]";
    };
});
```

本页只定义一次 `number`。每次调用 `mount` 都产生独立的 `count`、`max` 和事件处理函数。三个生命周期方法的 `this` 是同一个实例的私有上下文，所以 `update` 能调用 `this.set` 和 `this.setMax`。业务只拿到 `value`、`reset` 和框架提供的只读 `dom` 属性。普通 jQuery 事件回调中的 `this` 指向 DOM 元素，不能当成生命周期上下文。

`apply` 每次都按当前实例的 `count` 和 `max` 调用 `ZUI.resolve(dom, "disabled", {maxed: ...}, false)`：当实例 XML 上写了 `disabled="eval:data.maxed"` 时，根元素会留下 `disabled-if`，脚本在状态变化时重新求值并设置按钮禁用状态。这就是“动态属性与绑定”在组件里的落点：模板只负责转发属性，何时求值、应用到哪个 DOM 属性由组件决定。

## 3. 声明两个实例

保存为 `app/app.xml`。标签名选择模板，id 区分实例。把 `app.js` 声明放在窗口里，组件就可以在别的业务页面复用。

```xml
<window title="Counters" buttons="close" size="420x170" min="320x140">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <hlayout spacing="8">
      <counter id="a" height="32" message="A" start="2" max="3"
               disabled="eval:data.maxed"/>
      <counter id="b" height="32" message="B" start="10"/>
    </hlayout>
    <static id="status">Ready</static>
  </vlayout>
</window>
```

保存为 `app/app.js`。`ZUI.notify` 发出会冒泡的 DOM 事件，jQuery 将原始事件放在 `event.originalEvent` 上。这里读取事件携带的数字，不从按钮文字反推。

```js
ZionJS.ready(function () {
    $("#a, #b").on("counted.app", function (event) {
        var value = event.originalEvent.detail;
        $("#status").text(this.id + " = " + value);
    });
});
```

将 `app.xml` 拖入已打开的 `tests.exe` 窗口，或把 `app/app.xml` 作为 [C 宿主的入口](bridge.html)。点击两个按钮，观察各自的值。下面的片段可以放在刚才的 `ready` 回调末尾，逐段试验。

```js
var a = $counter("#a");
var b = $("#b").counter;
a.dom.trigger("click");
ZionJS.log([a.value(), b.value(), $("#status").text()].join(" / "));
```

从全新窗口执行这段代码，日志应为 `3 / 10 / a = 3`。组件选择器要求恰好一个已挂载的根节点。`$counter` 也接受单个 DOM 元素或只含一个元素的 jQuery 对象。选不到、选中多个、类型不符或尚未挂载都会报错。懒加载页应等到该页创建后再取实例。

## 4. ZUI 和页面运行时

`ui.js` 是每份文档都会加载的脚本。组件定义、订阅、模板节点和表达式缓存保存在脚本闭包内。应用和组件都通过 `ZUI` 访问这些能力。下面每个片段都可以单独放在双计数器的 ready 回调末尾，从新窗口观察日志。

### install 回调收到什么？

```js
ZUI.install(function (ui) {
    ZionJS.log(String(ui === ZUI));
});
```

日志输出 `true`。install 立即调用传入的函数。新窗口或重新加载文档会创建独立的 ZUI。原生端 ZionJSRuntime 管理窗口和消息循环。

### 状态应该放在哪里？

```js
$counter("#a").reset();
ZionJS.log($("#a").counter.value() + " / " + $("#b").counter.value());
```

日志输出 `0 / 10`。只重置了 A。共享辅助函数放在 install 闭包里。每个根在 mount 时获得自己的 count。生命周期方法用 this 共享本实例的私有状态。

### notify 把事件发给业务

```js
ZUI.install(function () {
    var button = $counter("#a");
    ZUI.notify(button.dom[0], "counted", 7);
    ZionJS.log($("#status").text());
});
```

日志输出 `a = 7`。按钮仍显示 2。notify 只发出冒泡事件。参数是原生节点、事件名和附带值。业务通过 event.originalEvent.detail 读取 7。

### on 和 emit 让模块互相通知

```js
ZUI.install(function () {
    ZUI.on("demo:format", function (unit) {
        ZionJS.log(unit);
    });
});
ZUI.install(function () {
    ZUI.emit("demo:format", "px");
});
```

日志输出 `px`。先订阅，再发送。事件只在本页运行时内传递，不经过 DOM。页面级监听放在 install，放进 mount 会让每个实例都订阅。

### 同一个组件，共享哪些数据和函数？

`ZUI.component("counter", ...)` 注册后，框架创建本页共享的 `ZUI.counter`。在注册后定义一次 clicks 和 format。每次点击只改变当前按钮的值，同时给共享的点击总数加一。

```js
var a = $counter("#a");
var b = $("#b").counter;
a.dom.trigger("click");
ZionJS.log([
    ZUI.counter.format(a.value()),
    ZUI.counter.format(b.value()),
    ZUI.counter.clicks
].join(" / "));
```

日志输出 `[3] / [10] / 1`。A 的值增加，B 不变，两个实例共用同一个格式化函数和点击总数。卸载单个实例不会清空组件共享的数据。

例如 `ZUI.gridbox.dragOwner` 是本页当前拖动列宽的表格根节点，空闲时为 null。`ZUI.gridbox.cancelDrag()` 取消这一次拖动。读取某张表的列宽则调用 `$gridbox("#files").widths()`。共享方法跟随组件脚本加载，先声明依赖脚本，再访问对应名称。

### 取得原生节点

```js
var button = $counter("#a");
ZionJS.log(String(button.dom[0] === $("#a")[0]));
```

日志输出 `true`。用 .dom 调用 jQuery 方法，用 .dom[0] 取得原生根节点。

### 查找预存的模板节点

```js
var box = ZUI.templates("#zui-okcancelbox");
ZionJS.log(String(box.length === 1 && box.is("[role=dialog]")));
```

日志输出 `true`。页面启动时，框架把隐藏模板容器从文档中摘下，保存它原来的直属节点。templates 按选择器过滤这些节点，返回新的 jQuery 集合，节点没有被克隆。可用 `ZUI.templates("[pages]")` 找到页签组。取已挂载组件请用 `$counter("#a")`。

### 挂载和释放一个副本

```js
ZUI.install(function () {
    var copy = $("#a").clone().attr("id", "copy");
    copy.insertAfter("#a");
    ZUI.mount(copy[0]);
    copy.counter.reset();
    ZionJS.log(String(copy.counter.value()));
    ZUI.unmount(copy);
    copy.remove();
});
```

日志输出 `0`。ZUI.mount 提取片段并挂载新节点。销毁时先调用 ZUI.unmount，再移除节点。

### 请求重新排版

```js
$("#status").text("Ready");
ZUI.layout();
ZionJS.log(String($("#a, #b").length));
```

日志输出 `2`。窗口有两个计数器。内容变化后调用 `ZUI.layout()`，布局模块自己过滤隐藏面板。

### 用 ZUI.clone 复制组件片段

先在脱离页面的临时容器中保存一份名为 badge 的片段。每次调用 `ZUI.clone` 都会得到新的节点。

```js
ZUI.install(function () {
    var box = $('<div><span fragment="badge"></span></div>');
    var root = box[0];
    ZUI.mount(root);

    $(ZUI.clone(root, "badge")).text("A").appendTo(box);
    $(ZUI.clone(root, "badge")).text("B").appendTo(box);
    ZUI.mount(root);

    ZionJS.log(box.children().first().text() + " / " +
               box.children().last().text());
    ZUI.unmount(root);
    box.empty();
});
```

日志输出 `A / B`。`mount` 提取了片段。再次调用 ZUI.mount 处理副本中的组件。最后先释放实例，再用 jQuery 清空容器。

`ZUI.clone(owner, fragment)` 的第二个参数是片段名，省略、只填空白或找不到片段都会报错。`box.clone()` 则是 jQuery 复制整个容器。

## 5. 更新、销毁和重新挂载

`ZUI.update` 显式调用可选的更新钩子，修改 DOM 属性不会自动调用它。临时隐藏控件时保留实例即可。移除子树前调用 `ZUI.unmount`，它先释放子节点，再释放父节点，保留 DOM。业务自己绑定的监听器仍由业务管理。

```js
var root = $("#a");
ZUI.update(root, {start: 8});
ZUI.unmount(root);
ZUI.mount(root);
var fresh = root.counter;
fresh.dom.trigger("click");
```

更新后 A 显示 8。重新挂载时它再次读取原始属性 2，点击后变为 3。此时要重新获取公开对象。重复挂载仍在使用的节点不会重复绑定。`ZUI.component` 会检查注册名，避免覆盖已有的全局函数或 jQuery 属性。窗口操作直接调用 `window.ontop(true)` 等方法。

## 6. 业务接入：页面与宿主如何消费组件

组件本身不持有业务数据或原生窗口。业务接入发生在三个明确位置：页面脚本（`app.js`）、宿主 C 回调、组件作者提供的公开接口。

### 6.1 页面脚本是接线层

`ZionJS.ready(fn)` 在语言表和页面运行时就绪后执行；DOM 与组件监听应注册在这里，不要放在顶层立即执行。回调里按需求选最窄的通道：

- 组件通知所属页面“发生了某件事”：用 `ZUI.notify(node, type, detail)` 派发冒泡 DOM 事件（示例中的 `counted`），或使用组件自己声明的回调选项；立即、同文档生效。详见 [JavaScript 接口参考](javascript.html)。
- 页面模块之间互相通知：用 `ZUI.on(name, fn)` / `ZUI.emit(name, ...args)`，立即、文档级、不经过 DOM，见上文第 4 节。
- 页面向 C 宿主查询或请求动作：用 `ZionJS.call(method, argsObject)`，同步返回宿主 JSON 解析结果；见 [C 宿主集成与测试](bridge.html) 与 [C 接口参考](api.html)。
- C 宿主向页面推送数据或指令：宿主调用 `zionjsPostToWeb(window, event, json)`，页面用 `ZionJS.on(event, fn)` 接收；异步入队，见 [C 宿主集成与测试](bridge.html)。
- 上报或诊断错误：用 `ZionJS.log(level, message)` 与 `console.*`，转发到宿主日志接收器；见 [C 接口参考](api.html)。

`ZionJS.on` 会替换同一文档中该事件名的旧处理器；多个视图需要同一事件时用一个分发器，或在页面内部用 `ZUI.on/emit`。`ZionJS.call` 会阻塞页面直到 C 回调返回，所以回调要短并返回 JSON 对象或布尔字符串；宿主回调在返回前投递的事件会在同步调用退栈后才送达。

### 6.2 状态归属与清理规则

- **实例状态放在 mount 闭包。** 计数、弹出层开关、拖动状态和定时器属于单个根节点；只返回业务需要的读取或操作方法。不要把每实例数据放进 `ZUI.<name>`。
- **共享辅助函数放在组件类型上。** 多实例共享的格式化、缓存或计数器放在 `ZUI.install` 回调中的 `ZUI.<name>.<成员>`，生命周期到文档关闭为止。
- **消费者拥有自己的监听器。** jQuery 绑定用命名空间（如 `.counter`）并在 `unmount` 中解绑；页面级监听属于页面。移除子树前调用 `ZUI.unmount(root)`，它会从子到父调用各实例的 `unmount` 且不移除 DOM。
- **代码改状态走显式钩子。** 修改 DOM 属性不会触发 `update`，应调用 `ZUI.update(root, changes)` 或公开方法。重复挂载仍在使用的节点不会重复绑定；卸载后重挂要重新获取 `$component(...)` 对象。
- **错误必须可观察。** 组件挂载抛错、绑定求值失败或未处理的宿主调用应通过普通桥接上报（`ZionJS.log`/`console.error`）；运行时保留 `window.__zionjsError` 并通过原生错误通道报告给宿主。

### 6.3 在业务中呼应实例状态与动态绑定

业务脚本不需要另存一份计数。实例状态属于组件实例：页面通过 `$counter("#a")`、`$counter("#b")` 读取各自的值，通过监听 `counted` 等组件事件知道哪次操作发生了变化；A 的 `max="3"` 和 `disabled="eval:data.maxed"` 写在实例 XML 上，由组件自己用 `ZUI.resolve` 求值并设置按钮状态。下面这段放在 `app.js` 的 ready 回调末尾：

```js
var a = $counter("#a");
var b = $counter("#b");
a.reset();
a.dom.trigger("click");
a.dom.trigger("click");
a.dom.trigger("click");
ZionJS.log([a.value(), a.dom.prop("disabled"),
            b.value(), b.dom.prop("disabled")].join(" / "));
```

日志输出 `3 / true / 10 / false`：A 加满三次后自己禁用，B 的计数和按钮状态完全不受影响。业务若要在运行时改变上限，应调用 `ZUI.update($("#a"), {max: 5})` 或公开方法，让组件在 `apply` 中重新求值绑定，而不是直接改 DOM 的 `disabled` 属性。动态绑定的语法和 `attr:`/`call:` 的用法见[编写组件模板](templates.html)与[模板语法参考](template-syntax.html#runtime-bindings)。

### 6.4 完整 API 范围

- 组件作者实现 `mount(dom)`、可选 `update(dom, changes)` 与 `unmount(dom)`，返回普通对象作为公开实例接口；框架自动附加只读 `.dom`（jQuery 对象）。见 [`ZUI.component`](javascript.html#ZUI.component)、[`ZUI.update`](javascript.html#ZUI.update)、[`ZUI.unmount`](javascript.html#ZUI.unmount) 与 [`ZUI.mount`](javascript.html#ZUI.mount)。
- 使用者通过 `$name("#id")`、`$("#id").name` 或 `$name(dom)` 访问实例；选择集必须恰好匹配一个已挂载根节点。内置组件的实例方法与共享成员见 [JavaScript 接口参考](javascript.html)；每个组件的 XML 参数、事件、示例与模板源码见[组件参考](window.html)。
- 宿主应用在 `onWebCall` 中应答 `ZionJS.call`，用 `zionjsPostToWeb` 推送事件；全部 C 声明、缓冲区生命周期和线程规则见 [C 接口参考](api.html) 与逐步教程 [C 宿主集成与测试](bridge.html)。

继续阅读 [JavaScript 接口参考](javascript.html)、[动态属性与绑定](templates.html)、[C 宿主集成与测试](bridge.html) 或 [编写组件模板](templates.html)。
