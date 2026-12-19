ZionJS 是面向可信本地内容的单进程桌面 UI 运行时。它不是通用浏览器，也不是业务应用框架。它的职责很窄：把声明式 XML 和小型组件模板编译成一份 HTML 文档，嵌入 WKE/WebKit 视图渲染，并在页面与 C 宿主之间提供一个小而明确的桥。

## 五个核心心智模型

先记住五件事，本站其余指南都是对它们的逐步展开。

| 模型 | 回答的问题 | 主要入口 |
| --- | --- | --- |
| **宿主拥有应用** | 业务数据、命令与消息循环放在哪里？ | `zionjs.h`、`ZionJSWindowOptions` |
| **XML 声明结构** | 窗口里有哪些控件、如何配置？ | `app.xml`、[组件参考](window.html) |
| **ZUT 编译视图** | 组件标签如何变成 HTML？ | `.zut` 模板、[模板编写](templates.html) |
| **页面运行时提供行为** | 控件如何保存状态、响应用户并与宿主交换数据？ | `ZUI`、`ZionJS`、`ZI18N`、[JavaScript API](javascript.html) |
| **主题和语言是数据** | 同一份文档和标记如何切换外观与文字？ | CSS 文件、译表 XML、[主题](themes.html)、[多语言](locale.html) |

## 架构分层

| 层 | 职责 | 拥有 | 不负责 |
| --- | --- | --- | --- |
| **C 宿主** | 创建窗口、驱动消息循环、应答 `ZionJS.call`、投递事件、决定业务状态 | 业务对象、进程生命周期、用户配置 | HTML 生成、组件内部实现 |
| **ZionJS C 运行时**（`zionjs.dll`） | 单一 STA UI 线程、窗口生命周期、WKE 嵌入与输入、LuaJIT 模板编译、HTML 缓存、语言服务、事件队列 | 窗口与视图、编译后的模板、桥接传输 | 业务数据模型、应用策略 |
| **页面运行时**（`bin/zionjs/*.js`） | `ZionJS.ready/call/on/log`、`window` 辅助方法、`ZUI` 挂载/布局/主题/翻译、随附 jQuery | 文档 DOM、组件实例、页面级状态 | 窗口创建、原生消息循环 |
| **视图与组件** | XML 结构、`.zut` 模板、组件脚本、CSS 主题、译表 | 控件行为与外观 | 原生窗口生命周期 |

整个应用是一个进程、一个 STA UI 线程和一到多个窗口。所有窗口共享 UI 线程；每个窗口有自己的 WKE 视图、文档和 JavaScript 全局环境。`ZUI` 与组件注册按文档隔离，新开一个窗口会得到全新的页面运行时；原生 `JSRuntime` 管理共享资源与消息循环。

## 生命周期：从入口文件到就绪页面

1. **创建。** `zionjsCreateWindow` 校验配置，按相对 `zionjs.dll` 的路径解析入口 XML（`preview` 模式可使用本地绝对路径），随即开始加载。函数立即返回句柄，页面此时尚未就绪。
2. **编译。** 文档加载器读取 XML，从框架目录及 XML 同级的 `components/` 解析组件模板，运行 LuaJIT 模板引擎并写入或复用 HTML 缓存。这一步是纯编译，不执行 JavaScript，也还没有 WKE 视图。
3. **渲染。** 宿主调用 `zionjsShowWindow` 或 `zionjsRunWindow`。WKE 加载生成的 HTML/CSS/JS；`DOMContentLoaded` 时安装译表，依次执行排队的 `ZionJS.ready` 回调，按文档顺序挂载控件，完成首次布局。
4. **交互。** 用户事件在页面内执行。组件用 `ZionJS.call(name, args)` 向宿主同步发命令，或用 DOM/页面事件通知本地监听者。宿主同步返回结果，也可用 `zionjsPostToWeb` 向 `ZionJS.on` 排队投递异步事件。
5. **释放。** 窗口关闭时先销毁 WKE 视图和 HWND，再释放文档的 Lua 状态与 COM 对象。使用共享循环时，`zionjsDestroyWindow` 会在当前消息处理退栈后统一清理；`zionjsQuitLoop` 可从任意线程唤醒循环，仍存活的窗口保持有效。

具体调用步骤见 [C 宿主集成](bridge.html)，完整函数原型见 [C 接口参考](api.html)。

## 宿主与页面之间的数据流

| 方向 | 机制 | 时机与语义 | 适合场景 |
| --- | --- | --- | --- |
| 页面 → 宿主 | `ZionJS.call(name, args)` → `onWebCall(window, method, args_json, opaque)` | 同步调用。返回 UTF-8 JSON，未处理的方法返回 `NULL`；返回串为借用内存，需保持有效到下次调用。 | 需要立即得到结果的查询或命令（校验、保存、当前选项）。 |
| 宿主 → 页面 | `zionjsPostToWeb(window, event, json)` → `ZionJS.on(event, fn)` | 异步入队；返回 1 表示已入队，不是已送达。字符串会被复制。 | 结果、通知、进度、恢复/显示窗口等请求。 |
| 组件 → 本地页面 | `ZUI.notify(node, type, detail)`（冒泡 DOM 事件）或 `ZUI.emit(name, ...args)`（文档级框架订阅） | 在文档内同步传递，不经过宿主。 | 把可复用控件接到所属页面或兄弟模块。 |
| C 宿主诊断 | `ZionJSLogOptions` + `zionjsSetLogOptions`、`window.onConsole` | 进程日志在产生日志的线程同步执行；控制台回调按窗口隔离。 | 调试与失败上报。 |

同步回调要短：`ZionJS.call` 执行期间页面在等待。耗时工作应先返回、在后台处理，再从所属 UI 线程检查窗口仍存活后投递结果。

## 所有权与线程规则

- **单一 STA UI 线程**负责创建与操作窗口、WKE 视图和原生控件；只有 `zionjsQuitLoop`、`zionjsAlloc`、`zionjsFree` 可在任意线程调用。
- **统一 UTF-8。** 传入和返回的字符串均为 UTF-8；需要长期保留的字符串由调用方复制。
- **借用结果。** `zionjsPostToWeb` 会复制参数；`onWebCall` 的返回串、宿主窗口/WebView/Lua 句柄、`zionjsGetLastError`、缓存状态串与解析结果均为借用，须在下次调用或窗口关闭前复制。
- **内存。** `zionjsAlloc` 分配的内存归调用方，用 `zionjsFree` 恰好释放一次；不要释放借用结果、句柄或其他分配器的内存，也不要跨 CRT `free`。
- **仅加载可信本地内容。** WKE 嵌入在宿主进程内且版本较老，无法隔离不可信页面；脚本与宿主同等信任级别。XML、ZUT、CSS、JS 和图片都必须是可信本地文件。

## 模板、组件与主题各自负责什么

- **模板**（`.zut`）是编译期规则：把一个组件标签连同属性、子节点转换成 HTML。模板可使用 Lua、片段、嵌套组件和动态绑定属性。详见[模板编写](templates.html)。
- **组件**追加行为：`ZUI.component(name, definition)` 注册 `mount(dom)`（以及可选 `update`/`unmount`）。每个挂载根拥有独立实例上下文和公开接口对象；组件名还保存当前文档的共享模块状态和函数。详见[组件与业务接入](components.html)。
- **业务消费**就是页面与宿主围绕组件的代码：`ZionJS.ready` 绑定 DOM/组件事件，`ZionJS.call` 与 C 同步通信，`ZionJS.on` 接收宿主回传事件，`ZionJS.log` 记录诊断信息。组件作者只暴露小型公开接口；使用者通过实例访问器（`$counter("#a")`）或 DOM/jQuery 事件组合它们；业务状态留在 C 宿主。
- **主题**通过 CSS 改变颜色、字体和控件皮肤：`bin/zionjs/themes/` 下的公共主题文件，加上组件 ZUT 旁的基础样式和按主题声明的覆盖样式。模板不按主题名分支，样式由级联与 `body.<theme>` 类控制。详见[主题与适配](themes.html)。
- **语言表**是以稳定字符串为键的数据。XML 的 label 可以直接写翻译键；`ZI18N` 与 `ZUI.translate` 负责应用，`ZionJS.on("languageChanged")` 用于刷新动态文案。详见[多语言](locale.html)。
- **动态绑定**是延后到运行时的决策：`eval:` 以 `data` 和根元素 `this` 执行缓存后的 JavaScript 表达式，`attr:` 读取根元素 HTML 属性，`call:` 调用带私有内嵌作用域的具名函数；组件用 `ZUI.resolve` 读取。详见[动态属性与绑定](bindings.html)。

## 阅读路径

- **第一次接触 ZionJS：** 本页 → [快速开始](index.html) → [模板编写](templates.html) → [组件与业务接入](components.html) → [C 宿主集成](bridge.html)。
- **编写界面：** [模板编写](templates.html) → [动态属性与绑定](bindings.html) → [主题与适配](themes.html) → [组件参考](window.html)。
- **编写宿主或发布 SDK：** [C 宿主集成](bridge.html) → [C 接口参考](api.html) → [构建、测试与发布](release.html)。
- **查精确签名：** [JavaScript 与组件 API](javascript.html) 与 [C 接口参考](api.html) 均由运行时表和 `zionjs.h` 生成；组件页列出参数、事件、示例与实际模板源码。

继续阅读[快速开始](index.html)运行最小示例，或从侧栏直接进入你正在处理的那一层。
