一个组件回答三个问题。它长什么样？每个实例怎样响应操作？业务能调用哪些方法？ZUT 定义 HTML 结构，JavaScript 定义行为和公开接口，窗口 XML 指定使用位置与参数。只展示固定内容的组件写一个模板就够了。

## 先看使用者拿到什么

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
    <button type="button" @{root} @{attributes} start="#{start or '0'}">
      {{ children() }}
      &nbsp;<strong></strong>
    </button>
  </template>
</zui>
```

ZionJS 用 XML 标签传入的参数调用模板，Lua 执行后生成一个原生按钮。`@{root}` 标记要挂载行为的元素，`@{attributes}` 转发 id、高度等通用属性。`start` 由模板显式输出，`children()` 放入按钮文字，`strong` 留给脚本显示数字。根节点与接收 id 的元素可以不同，选择组件时要选前者。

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

            function set(next) {
                count = number(next);
                $output.text(count);
            }

            function increment() {
                ZUI.counter.clicks++;
                set(count + 1);
                ZUI.notify(dom, "counted", count);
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

    ZUI.counter.clicks = 0;
    ZUI.counter.format = function (n) {
        return "[" + n + "]";
    };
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

继续阅读 [JavaScript 接口](javascript.html)、[动态条件](menu.html) 和 [模板与 XML](templates.html)。
