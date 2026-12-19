**ZionJS 是一个随你的程序一起运行的小型桌面界面运行时。** 它不是浏览器，也不是完整的业务框架。你用 XML 描述窗口，用 `.zut` 模板把标签变成 HTML，用页面脚本处理交互，再由自己的 C 宿主保存数据；ZionJS 负责把 XML 和模板编译成文档、放进内嵌的 WKE 视图渲染，并在页面和 C 之间搭桥。

## 用 counter 认识它

回忆[最小演示](index.html)里的四个文件：

- `app.xml` 声明窗口里有什么：一个 `<counter>` 标签和一个 `<static id="total">` 数字。
- `counter.zut` 说明 `<counter>` 标签生成什么 HTML：一个按钮，按钮文字来自 `#{message}`。
- `app.js` 在页面里响应点击，用 `ZionJS.call("js-add", ...)` 请求宿主加一，用 `ZionJS.on("native-count", ...)` 接收宿主发回的新数字。
- `main.c` 是 C 宿主：它创建窗口、保存 `count` 变量，收到 `js-add` 后把新值通过 `zionjsPostToWeb` 发回页面。

所以一个 ZionJS 应用始终是两边配合：一边是页面（XML、模板、CSS、JS 和框架自带的 `ZUI`/`ZionJS` 运行时），另一边是拥有窗口和业务数据的 C 宿主。ZionJS 负责把它们接起来。

## 分层看一次点击

这些层就是你在 counter 里看到的几部分，不需要背成另一套概念：

- **C 宿主**负责窗口生命周期、消息循环和业务状态。它调用 `zionjsCreateWindow`、`zionjsRunWindow`，在 `onWebCall` 里应答页面的请求，用 `zionjsPostToWeb` 把结果或通知发回页面。
- **ZionJS 运行库（`zionjs.dll`）**加载并编译 XML 与 `.zut` 模板，生成 HTML 和缓存；它嵌入 WKE 显示页面，管理单一 UI 线程、输入事件、语言表和调用队列。
- **模板与视图**决定结构和外观。XML 选择组件并传入属性、子节点；模板在编译期用 `#{...}`、`if`、`@{...}` 等生成 HTML；CSS 主题只改变样式，语言表只改变文字。
- **页面运行时**在每份文档里提供 `ZionJS`、`ZUI`、`ZI18N` 和 jQuery。`ZionJS.ready` 等页面就绪后执行；`ZUI` 负责挂载组件、布局和翻译；组件脚本通过 `mount` 保存每个实例自己的状态。
- **业务接线**留在页面脚本和 C 宿主之间：页面用 `ZionJS.call` 发请求、`ZionJS.on` 收事件；宿主决定请求怎么处理、状态放在哪里。组件只负责自己的显示、实例状态和对外公开的小接口。

## 一次点击从哪里来到哪里去

以 counter 的 `+1` 为例：

1. 用户点击按钮，普通 DOM 事件触发 `app.js` 里 `$("#add").on("click", ...)` 的处理函数。
2. 处理函数调用 `ZionJS.call("js-add", {})`。这是页面 → 宿主的同步请求：C 运行库把方法名和参数交给宿主的 `onWebCall`，页面等待返回值。
3. `main.c` 里的 `receive` 判断方法名是 `js-add`，把 `count` 加一，再调用 `zionjsPostToWeb(window, "native-count", json)` 把新数字排入页面事件队列，并同步返回 `"true"`。
4. 同步调用返回后，队列中的 `native-count` 事件送到页面，触发 `ZionJS.on("native-count", ...)` 回调，回调把新数字写入 `#total`。
5. 如果页面调用了一个宿主没有处理的方法，`onWebCall` 返回 `NULL`，`ZionJS.call` 返回假值，页面脚本可以据此记录错误。

从打开窗口到关闭也是同样的顺序：

1. `zionjsCreateWindow` 读取并编译入口 XML 和 `.zut` 模板，写出或复用 HTML 缓存，返回窗口句柄。
2. 宿主调用 `zionjsShowWindow` 或 `zionjsRunWindow`，WKE 加载生成的 HTML/CSS/JS，页面依次执行 `ZionJS.ready` 回调并挂载组件。
3. 用户操作在页面中运行；页面与宿主按上面的方式交换命令和事件。
4. 关闭窗口时先销毁 WKE 视图和窗口，再释放文档的 Lua 状态；共享消息循环模式下，由 `zionjsDestroyWindow` 负责释放。

## 谁拥有什么

- **线程：** 所有窗口都在同一个 STA UI 线程上创建和操作，消息循环也由它派发；只有 `zionjsQuitLoop`、`zionjsAlloc` 和 `zionjsFree` 可以在其他线程调用。
- **数据：** 业务数据、窗口关闭时机和配置由 C 宿主拥有；每个组件实例的局部状态放在组件脚本的 `mount` 闭包里；页面只持有当前文档的 DOM 和临时状态。
- **字符串与内存：** 所有文本都是 UTF-8。默认返回的字符串和句柄是借用的，需要长期保留时要自己复制；`zionjsAlloc` 分配的内存由调用方用 `zionjsFree` 释放一次，不要释放借用内存或跨 CRT 释放。
- **错误与日志：** C 端失败后立即读取 `zionjsGetLastError()`；页面可以用 `ZionJS.log` 或 `console.*` 上报，宿主通过日志选项或 `onConsole` 接收。
- **信任边界：** WKE 嵌入在宿主进程内，不能隔离不可信页面。只加载可信的本地 XML、ZUT、CSS、JS 和图片。

## 继续读

- 想动手改界面：[编写组件模板](templates.html) → [在业务中接入组件](components.html)
- 想接入 C 宿主并验证：[C 宿主集成与测试](bridge.html)
- 想查完整细节：[模板语法参考](template-syntax.html) · [JavaScript 接口参考](javascript.html) · [C 接口参考](api.html)
- 外观、多语言与发布：[主题与适配](themes.html) · [多语言](locale.html) · [构建、测试与发布](release.html)
