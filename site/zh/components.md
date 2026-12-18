一个组件回答三个问题。它长什么样？每个实例怎样响应操作？业务能调用哪些方法？ZUT 定义 HTML 结构，JavaScript 定义行为和公开接口，窗口 XML 指定使用位置与参数。只展示固定内容的组件写一个模板就够了。

## 先看使用者拿到什么

本例做两个计数按钮。A 从 2 开始，B 从 10 开始。点一下 A，按钮显示 A 3，状态文字显示 `a = 3`，B 仍然是 10。计数和绘制由按钮负责，业务只监听 `counted` 事件。

- `$("#a")` 取得 jQuery 选择集，可以绑定事件、修改样式。
- `$counter("#a")` 和 `$("#a").counter` 取得同一个组件的公开对象。后者是属性，末尾不加括号。
- `$counter("#a").value()` 读取 A 的值。`$("#b").counter.reset()` 只清零 B。
- `$counter("#a").dom` 回到根节点的 jQuery 对象，`.dom[0]` 取得原生节点。

## 1. 定义按钮的结构

在可执行文件旁新建 `app` 目录。将下面的文件保存为 `app/components/counter.zut`。所有文件都用 UTF-8。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <script for="counter" src="components/counter.js"/>

  <template name="counter"><![CDATA[
    <button type="button" @{root} @{attributes} start="#{start or '0'}">
      {{ children() }} <strong></strong>
    </button>
  ]]></template>
</zui>
```

ZionJS 用 XML 标签传入的参数调用模板，Lua 执行后生成一个原生按钮。`@{root}` 标记要挂载行为的元素，`@{attributes}` 转发 id、高度等通用属性。`start` 由模板显式输出，`children()` 放入按钮文字，`strong` 留给脚本显示数字。根节点与接收 id 的元素可以不同，选择组件时要选前者。

`for="counter"` 控制脚本是否随页面加载。`src` 只指定代码来源，路径相对窗口 XML。两个实例共用一份脚本。内联写法也直接执行脚本，需显式调用 `ZUI.component`。包含 XML 特殊字符时用 CDATA。写在窗口 XML 中的业务脚本在初次挂载之后执行。

## 2. 让每个按钮拥有自己的值

保存为 `app/components/counter.js`。先看最外层的 `install`，再看每次挂载执行的 `mount`，最后看它返回了哪些方法。

```js
ZUI.install(function (runtime) {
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

            function set(next) {
                count = number(next);
                $output.text(count);
            }

            function increment() {
                set(count + 1);
                runtime.notify(dom, "counted", count);
            }

            set(count);
            $button.on("click.counter", increment);
            this.set = set;
            this.dispose = function () {
                $button.off("click.counter", increment);
            };

            return {
                value: function () { return count; },
                reset: function () { set(0); }
            };
        },

        update: function (dom, changes) {
            if (changes.start !== undefined) this.set(changes.start);
        },

        unmount: function (dom) {
            this.dispose();
        }
    });
});
```

本页只定义一次 `number`。每次调用 `mount` 都产生独立的 `count` 和事件处理函数。三个生命周期方法的 `this` 是同一个实例的私有上下文，所以 `update` 能调用 `this.set`。业务只拿到 `value`、`reset` 和框架提供的只读 `dom` 属性。普通 jQuery 事件回调中的 `this` 指向 DOM 元素，不能当成生命周期上下文。

## 3. 声明两个实例

保存为 `app/app.xml`。标签名选择模板，id 区分实例。把 `app.js` 声明放在窗口里，组件就可以在别的业务页面复用。

```xml
<window title="Counters" buttons="close" size="480x320">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="a" height="32" start="2">A</counter>
    <counter id="b" height="32" start="10">B</counter>
    <static id="status">Ready</static>
  </vlayout>
</window>
```

保存为 `app/app.js`。`runtime.notify` 发出会冒泡的 DOM 事件，jQuery 将原始事件放在 `event.originalEvent` 上。这里读取事件携带的数字，不从按钮文字反推。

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

## 4. runtime 属于谁

`runtime` 是当前文档内各模块共享的 JavaScript 对象。Lua 先生成 HTML，组件脚本登记定义，`ZUI.mount(document)` 初始化首批控件，随后执行业务脚本。以下小例子都基于前面的双计数器。每次只复制一段到 `ready` 回调末尾，重新打开窗口查看日志。

### 同一页面有几份 runtime？

```js
var first;
ZUI.install(function (runtime) {
    first = runtime;
});
ZUI.install(function (runtime) {
    ZionJS.log(String(first === runtime));
});
```

日志输出 `true`。两次 install 都立即执行，传入同一对象。另开窗口或重载文档会创建另一份。原生端的 ZionJSRuntime 则管理窗口和消息循环。

### 状态应该放在哪里？

```js
$counter("#a").reset();
ZionJS.log($("#a").counter.value() + " / " + $("#b").counter.value());
```

日志输出 `0 / 10`。只重置了 A。共享辅助函数放在 install 闭包里。每个根在 mount 时获得自己的 count。生命周期方法用 this 共享本实例的私有状态。

### notify 把事件发给业务

```js
ZUI.install(function (runtime) {
    var button = $counter("#a");
    runtime.notify(button.dom[0], "counted", 7);
    ZionJS.log($("#status").text());
});
```

日志输出 `a = 7`。按钮仍显示 2。notify 只发出冒泡事件。参数是原生节点、事件名和附带值。业务通过 event.originalEvent.detail 读取 7。

### on 和 emit 让模块互相通知

```js
ZUI.install(function (runtime) {
    runtime.on("demo:format", function (unit) {
        ZionJS.log(unit);
    });
});
ZUI.install(function (runtime) {
    runtime.emit("demo:format", "px");
});
```

日志输出 `px`。先订阅，再发送。事件只在本页运行时内传递，不经过 DOM。页面级监听放在 install，放进 mount 会让每个实例都订阅。

### provide 与 require 共享实现

```js
ZUI.install(function (runtime) {
    runtime.provide("demo:formatCount", function (n) {
        return "[" + n + "]";
    });
});
ZUI.install(function (runtime) {
    var format = runtime.require("demo:formatCount");
    ZionJS.log(format($counter("#b").value()));
});
```

日志输出 `[10]`。先加载提供方。require 只查询模块表，不读文件。重复登记或读取未登记的名称会报错。表格和列表用这种方式共享行处理函数。

### element 取出一个原生节点

```js
ZUI.install(function (runtime) {
    var node = runtime.element($("#a"));
    ZionJS.log(String(node === $counter("#a").dom[0]));
});
```

日志输出 `true`。可以传原生节点，也可以传只含一个元素的 jQuery 对象。多选或空选会报错。

### bank 和 instances 保存什么？

```js
ZUI.install(function (runtime) {
    var node = runtime.instances["zui-okcancelbox"];
    ZionJS.log(String($(node).parent()[0] === runtime.bank));
});
```

日志输出 `true`。默认消息框首次显示前位于移出文档树的模板容器 bank。instances 索引原有直属节点。取活组件仍用 $counter("#a")。

### 挂载和释放一个副本

```js
ZUI.install(function (runtime) {
    var copy = $("#a").clone().attr("id", "copy");
    copy.insertAfter("#a");
    runtime.mount(copy[0]);
    copy.counter.reset();
    ZionJS.log(String(copy.counter.value()));
    ZUI.unmount(copy);
    copy.remove();
});
```

日志输出 `0`。mount 先提取片段再挂载。mountControls 只处理挂载。clear 只清空子节点，应先释放子组件。

### 布局时筛选可见节点

```js
ZUI.install(function (runtime) {
    var nodes = runtime.shown(document.body, "#a, #b");
    ZionJS.log(String(nodes.length));
});
```

日志输出 `2`。shown 跳过范围内自身或祖先标有 hidden 的节点，不检测遮挡。engines 保存布局引擎。业务修改内容后通常调用 ZUI.layout()。

### part 如何复用同一份片段？

先在脱离页面的临时容器中保存一份名为 badge 的片段。每次调用 `part` 都会得到新的节点。

```js
ZUI.install(function (runtime) {
    var box = $('<div><span fragment="badge"></span></div>');
    var root = box[0];
    runtime.mount(root);

    $(runtime.part(root, "badge")).text("A").appendTo(box);
    $(runtime.part(root, "badge")).text("B").appendTo(box);
    runtime.mountControls(root);

    ZionJS.log(box.children().first().text() + " / " +
               box.children().last().text());
    ZUI.unmount(root);
    runtime.clear(root);
});
```

日志输出 `A / B`。`mount` 提取了片段。副本已是普通节点，`mountControls` 只初始化其中带挂载标记的控件。最后先释放实例，再用 `clear` 清空容器。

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

继续阅读 [JavaScript 接口](javascript.html)、[动态条件](menu.html) 和 [模板与 XML](templates.html)。
