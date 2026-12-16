# ZionJS

Windows x64 桌面 UI 框架。程序调用 zionjs.dll 的 C 接口。LuaJIT 展开 XML 和 ZUT，WKE 在同一进程渲染 HTML、CSS、ES5，宿主与页面交换 UTF-8 JSON。适合受信任的本地界面。

## 运行

直接双击 bin\demo.exe 打开问候示例，或者在项目 / SDK 根目录运行以下命令。每个示例底部都能切换样式。

```powershell
.\bin\demo.exe hello.xml
.\bin\demo.exe controls.xml --classic
.\bin\demo.exe layout.xml
```

- hello 展示 JS 调 C、C 调宿主自有 Lua 状态、返回 JSON。修改名字后回车或点击发送。
- controls 展示筛选、表头列宽拖动、行内按钮与右键菜单。示例数据只保留在内存中。
- layout 使用 VFL 创建等宽两栏。拖动窗口观察列宽，操作滑块和复选框查看预览。

## 布局与部署

复制完整 bin 目录。其根目录除了 zion 文件夹，只有 EXE 和 DLL。将 demo.exe 换成自己的宿主也可运行。

| 位置 | 用途 |
| --- | --- |
| bin/ | demo.exe、zionjs.dll、lua51.dll、wke.dll 和 3 个 VC 运行库 |
| bin/zion/ | 示例 XML、JS、CSS，框架脚本、主题、Lua 模板编译器和同名 HTML 缓存 |
| bin/zion/zui-components/ | 34 个 .zut 组件模板，文件名和根标签对应 |
| bin/zion/autolayout/ | 本地 VFL 求解器及许可证 |
| include/zionjs.h、lib/zionjs.lib | C 头文件和 Release 导入库 |
| include/luajit/、lib/lua51.lib | 宿主直接使用 LuaJIT 的可选开发文件 |
| examples/demo.c | 纯 C 宿主完整源码 |

入口相对 zionjs.dll 旁边的 zion 目录解析，和进程工作目录无关。hello.xml 对应 hello.html。XML、Lua 或组件变化会使缓存失效。脚本、样式在启动时内联，修改后重启即可。目录不可写时使用内存。不要分发运行时生成的缓存。

## 接入

最小用法见 [C 接口与模板说明](docs/api.md)。只使用窗口 API 的宿主包含 zionjs.h 并链接 zionjs.lib 即可。框架和示例通过 lua51.lib 动态链接同一个 lua51.dll；宿主不需要访问框架内部状态。

## 从源码构建

使用 Windows x64、VS 2022 桌面 C++ 工作负载、Windows SDK。将 zmake 的 bin 目录加入 PATH，确保 zmake.bat 和 premake5.exe 可用。项目配置在 zmake.lua。VS 工程由 zmake 生成，无需手改。build.bat 默认调用 zmake.bat vs2022 后构建 dll-release|x64。独立 SDK 包只供使用，重建框架请用源码仓库。

```powershell
.\build.bat r
python -B tests/smoke.py
python -B tests/desktop.py
python -B tools/package.py
```

smoke 仅用标准库，覆盖独立部署、三份示例、缓存失效、错误配置、C ABI 和事件。desktop 需 pywin32 及 Pillow，使用可交互桌面，只捕获自己启动的示例客户区，截图在 build/screens。package 生成 dist/ZionJS-x64.zip，并解压验证。

LuaJIT 的头文件、导入库和运行库随仓库提供。需要从随附源码重新生成时，在没有占用 lua51.dll 的进程时执行 .\tools\zluajit.cmd build\luajit x64，再构建框架。第三方来源见 [清单](docs/dependencies.md)。

## 边界

首版为单进程单活动窗口、主线程 STA、同步 JS 调用。请仅运行自己信任的 XML、模板、脚本和资源。WKE 是老版本 WebKit，不依赖 WebView2，也不提供现代浏览器的进程隔离或对网络请求的全面拦截。请勿把不可信网页接到原生桥。
