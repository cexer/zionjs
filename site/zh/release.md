## 总览：构建、验证、打包、发布

ZionJS 有两类产物：原生运行库（`zionjs.dll` 及运行依赖、资源目录）和静态手册 `build/pages`（独立 `gh-pages` worktree）。顺序固定：

1. **构建** x64 Release DLL 与测试程序（`build.bat r` 或 Visual Studio 解决方案）。
2. **验证** 静态模板/API 检查与真实 WKE 冒烟/回归测试。
3. **打包** 带版本号的 SDK ZIP，并验证换目录解压可用。
4. **发布** 仅在明确要求时进行（网站 worktree 和/或 Release 附件）。

## 构建

准备 Windows x64、VS 2022 的 C++ 桌面开发工具和 Python 3，并确保 `PATH` 可找到 zmake。在仓库根目录执行：

```bat
build.bat r
```

`build.bat r` 会用 zmake 重新生成工程并编译 `dll-release | x64`；工程文件已是最新时也可以直接打开 `zionjs-vs2022.sln` 编译。产物输出到 `bin/`（`zionjs.dll`、`wke.dll`、LuaJIT、运行库 DLL、`tests.exe` 和 `bin/zionjs/` 资源树）。文件版本来自 `ZIONJS_FILE_VERSION_STRING`，手册页眉自动读取 `src/version.h`；ABI 1.0（`ZIONJS_ABI_VERSION`）与文件版本独立管理。

## 测试与验证

```bat
python -B tests/smoke.py
python -B site/check.py
python -B site/check_examples.py
python -B tools/package.py
```

每一项检查证明什么：

- `tests/smoke.py`：真实 WKE 下的原生窗口创建、桥接、语言和日志行为。
- `site/build.py` + `site/check.py`：双语文档生成、链接、锚点、组件清单、教程/API 表完整性。
- `site/check_examples.py`：手册全部可复制代码块能用本地 DLL/WKE 编译/运行；主题指南执行 ink → modern → ink 往返。
- `tools/package.py`：带版本号 SDK ZIP 布局与换目录解压验证。

**桌面隔离：** 冒烟测试和 SDK 打包都会启动桌面窗口，`--smoke` 也会显示窗口。无人值守时应在独立测试会话中运行，避免抢占当前桌面焦点；如必须使用当前桌面，先取得本次运行的明确许可，并单独报告未验证的交互。静态检查 `site/check.py` 可不显示窗口运行。

## 打包与部署应用

打包会递增 DLL 文件版本，并解压到新位置验证 SDK。SDK 包含 `include/`、`lib/`、`bin/tests.exe`、示例资源、[zdevtools](zdevtools.html) 和离线手册。独立工具使用 `bin/zdevtools.exe`。应用内调试只需要运行库和完整的 `bin/zionjs/` 资源目录，其中包含 `devtools.js` 和 `devtools/`。发布自己的产品时，在 EXE 旁放置：

- SDK `bin/` 中的六个运行库 DLL（包括 `zionjs.dll` 及 WKE/LuaJIT 依赖），
- 完整的 `bin/zionjs/` 资源树（模板、组件脚本/CSS、主题、jQuery、`ui.js`、编译器），
- 自己的 `app/` 目录，内含 `app.xml`、业务 JavaScript 和 `components/`，
- 许可说明（ZionJS 0BSD、WKE 许可及第三方条款）。

不要把生成的 HTML 缓存、日志和个人设置打进包。`entry` 路径相对 `zionjs.dll` 解析；`preview = 1` 时 `entry` 为可信的本地绝对 XML 路径，且不写磁盘缓存。

## 网站发布

手册生成器写入 `build/pages`，它是独立的 `gh-pages` worktree；不存在时创建：

```bat
git worktree add --track -b gh-pages build/pages origin/gh-pages
```

在源仓库根目录生成并校验：

```bat
python -B site/build.py
python -B site/check.py
python -B site/check_examples.py
```

检查英文根目录与 `zh/` 镜像。源码改动提交到 `master`，生成文件在 `gh-pages` worktree 单独提交；仅在要求时推送，并核对该远端 SHA 及对应部署页面。浏览器中的导航、语言切换、复制按钮、搜索和主题预览验证与 WKE 渲染验证是两回事。

## 故障排查

- **没有窗口/加载失败：** 检查 `entry` 是否相对 `zionjs.dll`（或 `preview = 1` 使用绝对路径），并确认全部 DLL 与 `bin/zionjs/` 都在 EXE 旁。缺少依赖时 Windows 可能在进入 `main` 前终止程序。每个失败调用后立即读 `zionjsGetLastError()`。
- **缓存疑问：** `zionjsGetCacheState` 返回 `written`、`hit` 或 `memory`；`memory` 表示只做内存渲染、未用磁盘缓存。生成的 HTML 不提交，修改源文件 XML/ZUT/CSS/JS，不要改缓存。
- **日志：** 用 `zionjsSetLogOptions` 传入级别、回调和 opaque 上下文，级别为 `DEBUG`、`INFO`、`WARNING`、`ERROR`；示例日志追加在 `bin/log/`。JS 中用 `ZionJS.log("warning", "Missing value")` 或 `console.*`；`ZionJS.log` 返回宿主是否接受。
- **主题/布局：** 运行 `site/check_examples.py` 或在 WKE 中实测；确认组件样式声明放在对应 ZUT 旁，且主题名与 `body.<theme>` 匹配。
- **许可与安全：** 只加载可信本地内容。再分发前核对 [WKE 许可](licenses/wke/NOTICE.txt)、第三方许可及微软运行库条款。Windows 构建未启用 SwinX。
