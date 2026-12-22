# ZionJS

[English](README.md) · [中文文档](https://cexer.github.io/zionjs/zh/) · [计数器示例](examples/counter/)

ZionJS 用一个 C 宿主、一个 XML 视图和少量 LuaJIT 组件模板构建 Windows x64 桌面界面。宿主拥有窗口、消息循环和业务数据；ZionJS 把视图编译为 HTML，嵌入 WKE/WebKit 渲染，并在页面与 C 之间传递 JSON。

[下载 x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [中文文档](https://cexer.github.io/zionjs/zh/) · [C 接口参考](https://cexer.github.io/zionjs/zh/api.html) · [JavaScript 接口参考](https://cexer.github.io/zionjs/zh/javascript.html)

## 框架分层

- **C 宿主：**你写入口、回调、状态和消息循环；ZionJS 提供窗口生命周期、单一 STA 循环、C ABI 与 JSON 桥。
- **XML 视图：**你写含控件、布局与绑定属性的 `app.xml`；ZionJS 提供解析器、组件解析和 HTML 缓存。
- **模板与组件：**你写 `.zut` 模板、组件脚本和公开接口；ZionJS 提供 LuaJIT 编译器、挂载、实例访问器和事件。
- **页面运行时：**你写 `ZionJS.ready` 接线与界面规则；ZionJS 提供 `ZionJS`、`ZUI`、`ZI18N`、随附 jQuery 和布局。
- **外观与语言：**你写 CSS 样式/主题和译表；ZionJS 提供级联、按组件的主题覆盖和运行时切换。
- **分发：**你写构建、打包与宿主适配；ZionJS 提供 SDK 目录布局、诊断和缓存键。

## 快速开始

1. 克隆仓库并直接运行仓库内的 Release 程序。`bin\tests.exe` 打开组件画廊，`bin\tests.exe hello.xml` 打开最小 XML 窗口；把任意可信本地 XML 文件拖入 `tests.exe` 窗口可在内存中预览。
2. 在仓库根目录打开 **VS 2022 x64 本机工具命令提示符**，运行 `examples\counter\build.cmd`，再运行 `build\counter\counter.exe`。SDK 包含 `include/` 和 `lib/`；接入自己的项目时，把六个运行库 DLL 和完整的 `bin/zionjs/` 目录放到 EXE 旁，业务 XML 和 JS 放到 `app/`，入口路径相对 `zionjs.dll`。
3. 阅读宿主指南，然后对照 [C 宿主集成与测试](https://cexer.github.io/zionjs/zh/bridge.html) 与 [C 接口参考](https://cexer.github.io/zionjs/zh/api.html) 运行第一个窗口。

画廊 XML 支持 **Win98**（默认）、**Windows XP（Luna 蓝色）** 和**现代主题**：在 `window` 上设置 `theme="winxp"`/`theme="modern"`，或运行时调用 `ZUI.theme("winxp")`。组件基础样式与主题覆盖放在各自 `.zut` 旁，公共主题文件在 `bin/zionjs/themes/`。

| Win98 | Windows XP · Luna | 现代主题 |
| --- | --- | --- |
| [![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png) | [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png) | [![ZionJS · 现代主题](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=zh_CN
bin\tests.exe gallary.xml --lang=zh_CN --alternate
```

仓库中有完整 [gallary.xml](bin/tests/gallary.xml) 和 [计数器示例](examples/counter/)。画廊中每个组件一个页签，右侧事件框保留最近 200 条记录。运行 `bin\tests.exe overview.xml` 可打开组件参考页使用的紧凑概览。

## 用 zdevtools 调试窗口

解压 [x64 SDK](https://github.com/cexer/zionjs/releases/latest)，运行 `bin/tests.exe` 并按 **F12**。也可以启动 `bin/zdevtools.exe`，打开 `bin/tests/gallary.xml`。点击「拾取」，再点组件画廊的搜索框，就能对照 XML 声明、实际 HTML、盒模型和布局规则。在「控制台」输入 `$0.id`，回车即可确认选中的元素。

将自己的可信 XML 拖进任一窗口，双击属性值或 CSS 声明即可试改。保存源文件后预览自动刷新。详见 [zdevtools 使用教程](https://cexer.github.io/zionjs/zh/zdevtools.html) 或 [离线手册](docs/zdevtools.md)。

![在 zdevtools 中查看画廊搜索框的 XML、实际宽度和控制台输出](docs/images/zdevtools-zh_CN.png)

在 `bin/zdevtools.exe` 中打开 `bin/tests/debug/debug.xml`，切到「源码」。在 `debug.js` 第 4 行点击行号，再点示例窗口的「External JS」。黄色行是下一条将执行的语句。图中 `value` 仍是 40，按 **F10** 后变为 42。右侧展开 `item` 可查看字段和方法，悬停变量后点铅笔即可修改值。

![在 debug.js 第 4 行暂停，浮窗显示 value 为 40，右侧展开了 item.details](docs/images/sources-zh_CN.png)

## 核心机制与指南

第一次学习按此顺序阅读；已了解框架时按正在修改的层跳转：

- **[1. 最小演示](https://cexer.github.io/zionjs/zh/index.html)：** 用四个文件搭出 counter，展示 XML、模板、`js-add`/`native-count` 页面脚本和 C 宿主。
- **[2. 概念与架构](https://cexer.github.io/zionjs/zh/concepts.html)：** 用 counter 解释分层、一次点击的完整路径、生命周期、所有权、线程与信任边界。
- **[编写组件模板](https://cexer.github.io/zionjs/zh/templates.html)：** 继续用 counter 加功能，覆盖 `#{message}`、条件属性/元素、每实例状态和动态属性绑定；完整语法查[模板语法参考](https://cexer.github.io/zionjs/zh/template-syntax.html)。
- **[在业务中接入组件](https://cexer.github.io/zionjs/zh/components.html)：** 模板/组件类型/实例的区别、counter 的每实例状态与动态绑定呼应、公开接口、共享与实例状态、DOM/组件/宿主事件和生命周期清理。
- **[C 宿主集成与测试](https://cexer.github.io/zionjs/zh/bridge.html)：** 用 counter 演示 C 窗口、`js-add` 同步请求、`native-count` 排队事件、多窗口、日志与测试清单。
- **[主题与适配](https://cexer.github.io/zionjs/zh/themes.html) · [多语言](https://cexer.github.io/zionjs/zh/locale.html) · [构建、测试与发布](https://cexer.github.io/zionjs/zh/release.html)：** 样式级联、译表与回退、构建打包和发布。

两个最常见的闭环：

- **页面 → 宿主 → 页面：** `ZionJS.call("js-add", {})` 同步调用 `onWebCall`；宿主返回 JSON，也可稍后用 `zionjsPostToWeb(window, "native-count", json)` 推送结果，由 `ZionJS.on("native-count", fn)` 接收。完整示例见[快速开始](https://cexer.github.io/zionjs/zh/index.html)。
- **组件 → 页面：** `ZUI.notify(node, "counted", value)` 派发冒泡 DOM 事件；`ZUI.on/emit` 是文档级模块钩子。选择最窄的通道，只有 C 命令与查询才走宿主调用。

## 完整 API 参考

- **[C 接口参考](https://cexer.github.io/zionjs/zh/api.html)** — 全部 24 个导出函数（窗口生命周期、事件/诊断、模板/缓存解析、宿主句柄、语言、内存）、所有结构体/回调字段、`ZionJSLogLevel` 常量、ABI/线程/错误规则与所有权表。函数原型从 [zionjs.h](include/zionjs.h) 提取，并由检查脚本与 DLL 导出集比对。
- **[JavaScript 接口参考](https://cexer.github.io/zionjs/zh/javascript.html)** — 完整运行时生命周期、`ZionJS` 桥、`window` 控制器、`ZI18N`/`ZT`、`ZUI` 框架、组件共享成员、实例方法、页签/消息框控制器和 jQuery 插件，每条附可运行示例。
- **[组件参考](https://cexer.github.io/zionjs/zh/window.html)** — 站点侧栏列出全部控件、布局、对话框与框架内部模板：XML 参数与默认值、事件/回调、用法示例、实际 `.zut` 模板/CSS/JS 源码，以及对应实例 API 链接。

构建与测试见[构建、测试与发布](https://cexer.github.io/zionjs/zh/release.html)。`build.bat r` 构建 x64 Release DLL；`python -B tests/smoke.py` 运行 WKE 冒烟；`python -B site/build.py`、`python -B site/check.py`、`python -B site/check_examples.py` 生成并校验本手册和全部可复制示例；`python -B tools/package.py` 打带版本号的 SDK 并验证换目录解压。冒烟测试和打包都会启动桌面窗口，`--smoke` 也会显示窗口：无人值守时请在独立测试会话运行，避免抢占当前桌面焦点。失败时读 `zionjsGetLastError()`；示例日志按天追加到 `bin/log/tests-YYYY-MM-DD.log`。

## 多语言与部署

用 `zionjsLoadTranslateTable` 加载[语言表](bin/tests/zh_CN.xml)，再用 `zionjsSetTranslateLanuage`（现有 ABI 拼写）选择语言。`zionjsGetOSLanguage()` 返回 Windows 显示语言；示例在中文系统选 `zh_CN`，其余选 `en_US`。XML 写 `label="hello.greet"`；实时查宿主用 `ZI18N.get(key, fallback)`，读本地缓存用 `ZI18N.text(key)`/`ZT(key)`，动态文案用 `ZionJS.on("languageChanged", fn)` 刷新。产品分发时，在 EXE 旁放置六个运行库 DLL、`bin/zionjs/`、自己的 `app/` 目录和许可说明；生成的 HTML、日志与个人设置不要打进包。

完整宿主适配示例见 [ZTrayIt](https://github.com/cexer/ztrayit) 的[宿主适配器](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)与[窗口声明](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml)。

## 信任边界、许可与仓库

只加载可信本地资源并使用 ES5。WKE 嵌入宿主进程且版本较老，无法隔离不可信网页，渲染器崩溃也可能结束进程；XML、ZUT、CSS、JS 与图片都按可信输入对待。

自有代码使用 [0BSD](LICENSE)。分发前请核对[第三方许可](licenses/)、[WKE 许可](licenses/wke/NOTICE.txt)与微软运行库条款；Windows 构建未启用 SwinX。贡献与构建说明见 [AGENTS.md](AGENTS.md)。手册源文件在 `site/`，生成页面位于 `build/pages` 的 `gh-pages` worktree。
