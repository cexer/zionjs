# ZionJS

[English](README.md) · [中文文档](https://cexer.github.io/zionjs/zh/) · [计数器示例](examples/counter/)

ZionJS 用一个 C 宿主、一个 XML 视图和少量 LuaJIT 组件模板构建 Windows x64 桌面界面。宿主拥有窗口、消息循环和业务数据；ZionJS 把视图编译为 HTML，嵌入 WKE/WebKit 渲染，并在页面与 C 之间传递 JSON。

[下载 x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [中文文档](https://cexer.github.io/zionjs/zh/) · [C 接口参考](https://cexer.github.io/zionjs/zh/api.html) · [JavaScript 与组件 API](https://cexer.github.io/zionjs/zh/javascript.html)

## 框架分层

| 层 | 你编写 | ZionJS 提供 |
| --- | --- | --- |
| C 宿主 | 入口、回调、状态、消息循环 | 窗口生命周期、单一 STA 循环、C ABI、JSON 桥 |
| XML 视图 | 含控件、布局与数据绑定的 `app.xml` | 解析器、组件解析、HTML 缓存 |
| 模板与组件 | `.zut` 模板、组件脚本、公开接口 | LuaJIT 编译器、挂载、实例访问器、事件 |
| 页面运行时 | `ZionJS.ready` 接线与界面规则 | `ZionJS`、`ZUI`、`ZI18N`、随附 jQuery、布局 |
| 外观与语言 | CSS 样式/主题和译表 | 级联、按组件的主题覆盖、运行时切换 |
| 分发 | 构建、打包与宿主适配 | SDK 目录布局、诊断、缓存键 |

先看概念：[概念与架构](https://cexer.github.io/zionjs/zh/concepts.html) 说明分层、从加载到关闭的完整生命周期、数据流、所有权和可信本地内容边界。下面的指南都遵循“先具体实例，再规则，最后边界情况”的顺序。

## 快速开始

1. 克隆仓库并直接运行仓库内的 Release 程序。`bin\tests.exe` 打开组件画廊，`bin\tests.exe hello.xml` 打开最小 XML 窗口；把任意可信本地 XML 文件拖入 `tests.exe` 窗口可在内存中预览。
2. 在仓库根目录打开 **VS 2022 x64 本机工具命令提示符**，运行 `examples\counter\build.cmd`，再运行 `build\counter\counter.exe`。SDK 包含 `include/` 和 `lib/`；接入自己的项目时，把六个运行库 DLL 和完整的 `bin/zionjs/` 目录放到 EXE 旁，业务 XML 和 JS 放到 `app/`，入口路径相对 `zionjs.dll`。
3. 阅读宿主指南，然后对照 [C 宿主集成](https://cexer.github.io/zionjs/zh/bridge.html) 与 [C 接口参考](https://cexer.github.io/zionjs/zh/api.html) 运行第一个窗口。

画廊 XML 支持 **Win98**（默认）、**Windows XP（Luna 蓝色）** 和**现代主题**：在 `window` 上设置 `theme="winxp"`/`theme="modern"`，或运行时调用 `ZUI.theme("winxp")`。组件基础样式与主题覆盖放在各自 `.zut` 旁，公共主题文件在 `bin/zionjs/themes/`。

| Win98 | Windows XP · Luna | 现代主题 |
| --- | --- | --- |
| [![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png) | [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png) | [![ZionJS · 现代主题](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=zh_CN
bin\tests.exe gallary.xml --lang=zh_CN --alternate
```

仓库中有完整 [gallary.xml](bin/tests/gallary.xml) 和 [计数器示例](examples/counter/)。画廊中每个组件一个页签，右侧事件框保留最近 200 条记录。运行 `bin\tests.exe overview.xml` 可打开组件参考页使用的紧凑概览。

## 核心机制与指南

第一次学习按此顺序阅读；已了解框架时按正在修改的层跳转：

| 主题 | 指南 | 回答什么 |
| --- | --- | --- |
| 框架模型 | [概念与架构](https://cexer.github.io/zionjs/zh/concepts.html) | 各层职责、窗口/页面生命周期、宿主桥、所有权、线程与信任边界 |
| 模板编写 | [模板编写](https://cexer.github.io/zionjs/zh/templates.html) · [动态属性与绑定](https://cexer.github.io/zionjs/zh/bindings.html) | 从一个 `.zut` 模板到 Lua 表达式、片段、原生标签覆盖、`@{attributes}`、`@{root}`，以及运行时 `eval:`/`attr:`/`call:` 决策 |
| 组件与业务接入 | [组件与业务接入](https://cexer.github.io/zionjs/zh/components.html) | 模板/组件类型/实例的区别、计数器和公开接口、共享与实例状态、DOM/组件/宿主事件、生命周期清理、页面与 C 宿主如何使用组件 |
| 外观主题 | [主题与适配](https://cexer.github.io/zionjs/zh/themes.html) | 三层样式模型、资源声明、自定义主题步骤、运行时 `ZUI.theme` 切换与 WKE 验证 |
| 多语言 | [多语言](https://cexer.github.io/zionjs/zh/locale.html) | 译表、查询回退链、XML 标签、`ZI18N`/`ZT` 与实时语言切换 |
| 宿主桥接 | [C 宿主集成](https://cexer.github.io/zionjs/zh/bridge.html) | 最小 C 窗口、同步请求、排队事件、多窗口、诊断与退出 |
| 构建与发布 | [构建、测试与发布](https://cexer.github.io/zionjs/zh/release.html) | 构建、静态/WKE 测试、SDK 打包、运行目录布局与网站发布 |

两个最常见的闭环：

- **页面 → 宿主 → 页面：** `ZionJS.call("increment", {})` 同步调用 `onWebCall`；宿主返回 JSON，也可稍后用 `zionjsPostToWeb(window, "count", json)` 推送结果，由 `ZionJS.on("count", fn)` 接收。完整示例见[快速开始](https://cexer.github.io/zionjs/zh/index.html)。
- **组件 → 页面：** `ZUI.notify(node, "counted", value)` 派发冒泡 DOM 事件；`ZUI.on/emit` 是文档级模块钩子。选择最窄的通道，只有 C 命令与查询才走宿主调用。

## 完整 API 参考

- **[C 接口参考](https://cexer.github.io/zionjs/zh/api.html)** — 全部 24 个导出函数（窗口生命周期、事件/诊断、模板/缓存解析、宿主句柄、语言、内存）、所有结构体/回调字段、`ZionJSLogLevel` 常量、ABI/线程/错误规则与所有权表。函数原型从 [zionjs.h](include/zionjs.h) 提取，并由检查脚本与 DLL 导出集比对。
- **[JavaScript 与组件 API](https://cexer.github.io/zionjs/zh/javascript.html)** — 完整运行时生命周期、`ZionJS` 桥、`window` 控制器、`ZI18N`/`ZT`、`ZUI` 框架、组件共享成员、实例方法、页签/消息框控制器和 jQuery 插件，每条附可运行示例。
- **[组件参考](https://cexer.github.io/zionjs/zh/window.html)** — 站点侧栏列出全部控件、布局、对话框与框架内部模板：XML 参数与默认值、事件/回调、用法示例、实际 `.zut` 模板/CSS/JS 源码，以及对应实例 API 链接。

构建与测试见[构建、测试与发布](https://cexer.github.io/zionjs/zh/release.html)。`build.bat r` 构建 x64 Release DLL；`python -B tests/smoke.py` 运行 WKE 冒烟；`python -B site/build.py`、`python -B site/check.py`、`python -B site/check_examples.py` 生成并校验本手册和全部可复制示例；`python -B tools/package.py` 打带版本号的 SDK 并验证换目录解压。冒烟测试和打包都会启动桌面窗口，`--smoke` 也会显示窗口：无人值守时请在独立测试会话运行，避免抢占当前桌面焦点。失败时读 `zionjsGetLastError()`；示例日志按天追加到 `bin/log/tests-YYYY-MM-DD.log`。

## 多语言与部署

用 `zionjsLoadTranslateTable` 加载[语言表](bin/tests/zh_CN.xml)，再用 `zionjsSetTranslateLanuage`（现有 ABI 拼写）选择语言。`zionjsGetOSLanguage()` 返回 Windows 显示语言；示例在中文系统选 `zh_CN`，其余选 `en_US`。XML 写 `label="hello.greet"`；实时查宿主用 `ZI18N.get(key, fallback)`，读本地缓存用 `ZI18N.text(key)`/`ZT(key)`，动态文案用 `ZionJS.on("languageChanged", fn)` 刷新。产品分发时，在 EXE 旁放置六个运行库 DLL、`bin/zionjs/`、自己的 `app/` 目录和许可说明；生成的 HTML、日志与个人设置不要打进包。

完整宿主适配示例见 [ZTrayIt](https://github.com/cexer/ztrayit) 的[宿主适配器](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)与[窗口声明](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml)。

## 信任边界、许可与仓库

只加载可信本地资源并使用 ES5。WKE 嵌入宿主进程且版本较老，无法隔离不可信网页，渲染器崩溃也可能结束进程；XML、ZUT、CSS、JS 与图片都按可信输入对待。

自有代码使用 [0BSD](LICENSE)。分发前请核对[第三方许可](licenses/)、[WKE 许可](licenses/wke/NOTICE.txt)与微软运行库条款；Windows 构建未启用 SwinX。贡献与构建说明见 [AGENTS.md](AGENTS.md)。手册源文件在 `site/`，生成页面位于 `build/pages` 的 `gh-pages` worktree。
