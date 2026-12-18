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

每个窗口文档加载 `runtime.js` 时创建一份运行时。`ZUI.install(fn)` 立即调用 `fn(runtime)`，同一文档内所有模块收到同一个对象。再次调用 install 会再次执行回调。外部脚本按路径去重和 install 的行为是两件事。另开窗口或重载文档会创建新的运行时。

- 页面共享的工具和数据放在运行时。它维护模块表、事件订阅、布局引擎和模板节点。`runtime.bank` 是移出文档树的模板容器，`runtime.instances` 按 ID 索引其中的直属节点，不能用来查找任意已挂载组件。
- 同类组件共用的纯函数放在 install 闭包里，如 `number`。不要把自己的字段写到 runtime 上。
- 单个控件的值、监听器和清理函数放在 mount 闭包或实例的 `this` 上。把 count 移到 install 回调的共享作用域会让 A、B 误用同一个计数器。

### 从页面加载到实例挂载

1. Lua 根据 XML 生成页面，收集用到的组件脚本。它不执行 JavaScript。
2. WKE 加载框架脚本和组件模块。`install` 把运行时交给模块，`component` 记录定义，此时还没有调用按钮的 `mount`。
3. `ZUI.mount(document)` 提取模板片段，再为当前文档中标记过的控件创建实例。隐藏页可能要等后台任务或用户切换时才挂载。
4. 业务脚本在 `ZionJS.ready` 中订阅事件。点击 A 调用 A 的处理函数，只更新 A 的值。

如果只需要本地计数，组件可直接调用 `ZUI.component`。本例使用 `install`，因为要通过 `runtime.notify` 对外发送事件。这里的 runtime 是文档内的 JavaScript 对象。原生 C++ 的 ZionJSRuntime 管理窗口和消息循环，两者的职责和生命周期不同。

### 什么时候用 runtime

`runtime.notify(dom, type, detail)` 把控件事件交给页面。`runtime.on(name, fn)` 和 `runtime.emit(name, value)` 在本页的框架模块之间传递通知。后者不经过 DOM。页面级订阅放在 install 中，避免每次 mount 多订阅一次。业务响应按钮点击时用 jQuery 的 `.on()`。

需要共享跨组件实现时，在先加载的模块里用 `runtime.provide("rows", attachRows)` 登记函数。表格和列表模块用 `runtime.require("rows")` 取出函数，再传入各自的根节点。登记重名或读取缺失模块会报错。require 不读文件，先用 `script src` 按顺序声明依赖。

`runtime.part(owner, key)` 克隆当前组件保存的片段。动态插入的新子树可用 `runtime.mount(root)` 提取片段并挂载，`runtime.mountControls(root)` 只处理标记过的根。`runtime.element` 从单元素选择集取得 DOM，`runtime.clear` 只清空后代，清空前先释放子组件。`runtime.shown` 和 `runtime.engines` 供布局模块使用。应用层通常只需调用 `ZUI.layout()`。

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
