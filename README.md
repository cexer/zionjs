# ZionJS

Windows x64 桌面 UI 框架。程序调用 zionjs.dll 的 C 接口。LuaJIT 展开 XML 和 ZUT，WKE 在同一进程渲染 HTML、CSS、ES5，宿主与页面交换 UTF-8 JSON。适合受信任的本地界面。

## 运行

解压 dist/ZionJS-<版本>-x64.zip 或从源码构建后，直接双击 bin\tests.exe 打开问候示例，或者在解压目录或项目根目录运行以下命令。每个示例底部都能切换样式。

```powershell
.\bin\tests.exe hello.xml
.\bin\tests.exe controls.xml --alternate
.\bin\tests.exe layout.xml
.\bin\tests.exe --multi
```

- hello 展示 JS 调 C、C 调宿主自有 Lua 状态、返回 JSON。修改名字后回车或点击发送。
- controls 展示筛选、表头列宽拖动、行内按钮与右键菜单。示例数据只保留在内存中。
- layout 使用 VFL 创建等宽两栏。拖动窗口观察列宽，操作滑块和复选框查看预览。

## 布局与部署

应用发布只取 bin 根目录的 6 个 Release DLL 和 bin/zionjs 目录。SDK 随附 bin/tests.exe 及其运行所需的 bin/tests 示例资源。发布自己的应用时可以省略这些测试文件。把自己的宿主放在 DLL 同级，应用 XML、脚本可放在独立的 app 子目录。

| 位置 | 用途 |
| --- | --- |
| bin/ | tests.exe、zionjs.dll、lua51.dll、wke.dll 和 3 个 VC 运行库 |
| bin/zionjs/ | 框架脚本、主题和 Lua 模板编译器 |
| bin/tests/ | 示例 XML、JS、CSS 和同名 HTML 缓存 |
| bin/zionjs/zui-components/ | 34 个 .zut 组件模板，文件名和根标签对应 |
| bin/zionjs/autolayout/ | 本地 VFL 求解器 |
| include/zionjs.h、lib/zionjs.lib | C 头文件和 Release 导入库 |
| include/luajit/、lib/lua51.lib | 宿主直接使用 LuaJIT 的可选开发文件 |
| include/wke.h、lib/wke.lib | 宿主直接使用 WKE 的可选开发文件 |

ZionJSWindowOptions.entry 相对 zionjs.dll 所在目录解析，和进程工作目录无关。tests.exe 为文件名补上 tests/ 前缀。例如 tests/hello.xml 对应 tests/hello.html。应用脚本和样式相对入口 XML 解析，zionjs/ 前缀保留给框架资源。XML、Lua 或组件变化会使缓存失效。脚本、样式在启动时内联，修改后重启即可。目录不可写时使用内存。不要分发运行时生成的缓存。

## 接入

通过 [zionjsSetLogOptions](docs/api.md#日志) 注册分级日志回调。默认关闭。tests.exe 普通启动、--multi 和 --smoke 均将 UTF-8 日志追加到程序同级的 log/tests-YYYY-MM-DD.log，以本地日期分文件，跨日后下一条日志自动换文件。--smoke 同时输出到 stderr。

[框架结构](docs/architecture.md) · [多语言接口](docs/api.md#多语言)。问候示例可在简体中文和英文间切换，词表位于 bin/tests/zh_CN.xml 和 en_US.xml。

首次正式发布前，C ABI 固定为 1.0。开发期调整接口时不递增版本号。头文件、导入库和 DLL 应使用同一次构建的配套文件。

宿主用 zionjsPostToWeb 向页面投递事件，页面通过 ZionJS.call 调用宿主的 ZionJSWindowOptions.onWebCall（类型 ZionjsOnWebCall）。单窗口用 zionjsRunWindow，多窗口用 zionjsShowWindow、zionjsRunLoop 和 zionjsQuitLoop。窗口尺寸用 size、min、max 声明，如 size="820x510"。默认主题为 win98，不必写 theme。测试程序的 --alternate 切换到另一套样式。独立渲染可用 zionjsParseTemplate 和 zionjsParseTemplateFile。

最小用法见 [C 接口与模板说明](docs/api.md)。只使用窗口 API 的宿主包含 zionjs.h 并链接 zionjs.lib 即可。框架和示例通过 lua51.lib 动态链接同一个 lua51.dll；宿主不需要访问框架内部状态。

## 包版本

运行 python -B tools/package.py 即可构建、验证和打包。每次打包都递增 src/version.h 的四段文件版本，即使仅修改脚本或资源也会重新链接 DLL。脚本从 bin/zionjs.dll 的 Windows 文件版本资源读取版本号，生成例如 ZionJS-1.0.0.1-x64.zip，并核对包内 DLL。普通 build.bat 不升版。版本预留后如果构建或测试失败，不发布 ZIP，下一次允许跳号。提交发行改动时包含 src/version.h。首次发布之前 C ABI 始终保持 1.0。

## 从源码构建

使用 Windows x64、VS 2022 桌面 C++ 工作负载、Windows SDK。将 zmake 的 bin 目录加入 PATH，确保 zmake.bat 和 premake5.exe 可用。项目配置在 zmake.lua。VS 工程由 zmake 生成，无需手改。build.bat 默认调用 zmake.bat vs2022 后构建 dll-release|x64。独立 SDK 包只供使用，重建框架请用源码仓库。

```powershell
.\build.bat r
python -B tests/smoke.py
python -B tests/desktop.py
python -B tools/package.py
```

smoke 仅用标准库，覆盖独立部署、三份示例、缓存失效、错误配置、C ABI 和事件。desktop 需 pywin32 及 Pillow，使用可交互桌面，只捕获自己启动的示例客户区，截图在 build/screens。package 只生成 dist/ZionJS-<版本>-x64.zip，包含运行库、框架资源、头文件、导入库、示例资源和 tests.exe。测试源码与自动化脚本仅保留在源码仓库。打包脚本从仓库调用 tests/smoke.py 对解压后的 SDK 运行测试，验证通过才发布新文件，已有版本不覆盖。日志、调试符号和 HTML 缓存不入包。

LuaJIT 的头文件、导入库和运行库随仓库提供。需要从随附源码重新生成时，在没有占用 lua51.dll 的进程时执行 .\tools\zluajit.cmd build\luajit x64，再构建框架。第三方来源见 [清单](docs/dependencies.md)。

## 许可

ZionJS 自有代码采用 [Zero-Clause BSD（0BSD）](LICENSE)，允许商用、修改、闭源和再分发，无需署名或保留许可文本。第三方组件仍适用各自条款，见 [licences](licences/) 和 [依赖清单](docs/dependencies.md)。

## 边界

支持同一 STA 线程上的多窗口和同步 JS 调用。请仅运行自己信任的 XML、模板、脚本和资源。WKE 是老版本 WebKit，不依赖 WebView2，也不提供现代浏览器的进程隔离或对网络请求的全面拦截。请勿把不可信网页接到原生桥。
