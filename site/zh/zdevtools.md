## 先查清搜索框为什么是这个宽度 {#inspect}

解压 [Windows x64 SDK](https://github.com/cexer/zionjs/releases/latest)，运行 `bin/zdevtools.exe`。启动时只显示空检查器。打开 `bin/tests/gallary.xml` 后，画廊会在单独的窗口中显示。组件画廊是由 WKE 渲染的预览窗口，检查器把画面上的控件和对应的 XML 声明、组件模板、运行时 DOM 关联起来。

1. 点击「拾取」或按 Ctrl+Shift+C。移到画廊顶部的搜索框上，单击锁定。蓝框会保留在选中的控件上。按 Esc 可以取消拾取。
2. 查看左侧选中的 [gallary.xml](bin/tests/gallary.xml) 第 10 行。这个编辑框声明了 ID 和占位提示，却没有写宽度。
3. 看右侧「属性」页。横向布局把剩余宽度分给了编辑框，所以生效规则是 `fill（默认）`。图中外框为 598 × 30 CSS 像素。左右各扣掉 1px 边框和 4px 内边距，内容区宽度就是 588px。
4. 调整预览窗口宽度，观察「当前值」变化，XML 声明保持不变。检查器的两条竖分隔线和底部横分隔线也能拖动。

<!-- INSPECTOR -->

同一份 XML 声明可以生成多个实例。鼠标划过树节点，橙框指出第一个可见实例。要看列表中指定行的按钮，直接在预览中拾取。懒加载页面需要先切到对应标签页。纯 JS 创建的节点可能只能定位到上层组件。

## 从声明追到实际显示结果 {#props}

| 区域 | 能查到什么 |
| --- | --- |
| XML 树 | 按标签名或 ID 筛选，行号对应入口 XML。 |
| 详情 | 对照 XML、运行时 HTML 和 DOM 路径。盒模型按四边显示外边距、边框、内边距和内容尺寸。单击文件链接可调用系统关联的编辑器。 |
| 属性 | 比较配置值、布局引擎记录的生效规则和组件根节点的当前值。横线表示该项没有记录，组件内部的任意 JS 变量不会自动列出。 |
| CSS 规则 | 查看行内样式、当前匹配的选择器、伪类、文件来源和 `!important`。修改共享规则会影响全部匹配元素。 |
| 计算样式 | 搜索 WKE 计算出的最终值，包括继承结果。修改时只给选中元素增加行内覆盖。 |

试着双击宽度的当前值，输入 `240`。预览会随输入变化。回车或移开焦点会保留有效值，按 Esc 会撤销本次编辑。无效输入在失焦时回退。「添加」可以新增属性或行内样式，「移除」可以清掉一项声明。

试改只在当前预览中生效，不会写回源文件。改 x、y 会平移当前实例，不挤动旁边的控件。下次布局可能重写行内尺寸。若属性只在 Lua 生成 HTML 时使用，需要修改 XML 或 ZUT 后保存。

## 跟踪事件并执行 JavaScript {#console}

打开「事件」，在筛选框输入 `command`。退出拾取模式，在预览中点击一个操作按钮。单击日志可以反查仍挂载的触发实例。日志按颜色区分 DOM 输入、jQuery 事件、组件通知、框架信号和宿主调用。鼠标移动、滚动等高频事件会采样。点击「暂停」后停止追加事件。事件和控制台各保留最近 1,000 条记录。

重新拾取搜索框，在「控制台」中执行下面的表达式。

```js
[$0.id, $0.offsetWidth, $0.offsetHeight]
```

返回值的第一项应为 `"filter"`，后两项取决于窗口大小。代码在目标预览页执行，`$0` 指向刚才选中的 DOM 元素。Shift+Enter 换行，Enter 执行，上下方向键可以调出单行命令历史。预览页的 console 输出和异常显示在这里，检查器自身的诊断消息在「事件」里。

只打开可信项目，只执行自己理解的代码。热刷新会再次运行页面脚本，分享截图或日志前请使用模拟数据。

## 加载项目和热刷新 {#reload}

将本地 XML 拖到任一窗口，或点击「打开 XML」。也可以从 SDK 解压目录直接启动内置示例。

```powershell
.\bin\zdevtools.exe .\bin\tests\overview.xml
```

开启「自动刷新」后，保存入口 XML 或附近的 ZUT、JS、CSS 文件，工具会合并 220ms 内的连续变化，在内存中重建预览。加载失败时保留上一次可用窗口。查看「事件」里的错误，修正后再保存即可。F5 可手动刷新。工具会尝试恢复当前标签页，表单草稿、临时编辑和脚本状态不会保留。

工具默认使用 Win98 主题，中文系统显示简体中文，其他系统显示英文。「工具」切换检查器自身的语言和主题，「预览」切换目标窗口的语言和主题。目标项目要提供对应语言表。

## 模拟业务宿主 {#mock}

业务页面常通过 JS 向宿主取数据。在入口 XML 同目录放一份 UTF-8 编码的 `mock.json`，以方法名为键，值为该方法的固定返回结果。例如页面调用 `ZionJS.call("getProfiles")` 时，可以使用以下内容。

```json
{
  "getProfiles": {
    "profiles": [
      { "name": "Editor", "windowCount": 1 },
      { "name": "Notes", "windowCount": 0 }
    ]
  }
}
```

命令行的 `--mock path.json` 优先于同目录文件。完整案例可下载 [ZTrayIt](https://github.com/cexer/ztrayit)，保留 [app.xml](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml)、[mock.json](https://github.com/cexer/ztrayit/blob/master/bin/ui/mock.json)、脚本和语言文件的相对位置。打开 XML，进入「窗口配置」，拾取第 5 行的删除按钮。它与第 1 行共用同一份声明，但实例编号和位置不同。预览使用模拟记录，不会启动 ZTrayIt 托盘进程。

## 用 F12 检查正在运行的窗口 {#f12}

运行 `bin/tests.exe`，修改一个输入框的内容，按 **F12**。检查器直接读取当前窗口的值、XML 树和事件流。控制台中的表达式在目标页面执行，可以调用真实宿主。仅在可信的开发环境中启用。关闭检查器不会退出应用，关闭目标窗口时对应的检查器也会关闭。

两种模式共用 `bin/zionjs/devtools/`。应用内由 DLL 按需打开检查器，无须启动另一个 EXE。要打开其他 XML、使用模拟数据或热刷新预览，请使用独立工具。应用内的窗口创建和重新加载仍由宿主管理。

检查器把常规窗口位置、大小和三处分栏位置保存在当前 EXE 同目录的 `zdevtools.ini`，需要目录可写。独立工具再次启动时不会自动打开上次的文件。

### 检查 ZTrayIt 的真实窗口

先从托盘退出已运行的 ZTrayIt，在解压目录执行以下命令。

```powershell
.\ztrayit.exe --enable-devtools
```

启动后检查器自动打开。选择「拾取」并单击窗口中的控件，在控制台输入 `$0.id`。这里使用当前进程的配置和真实宿主回调，不读取 `mock.json`。关闭检查器后，回到应用按 **F12** 即可重开。开关仅对本次 ZionJS 启动生效，默认关闭。

## 在 C 宿主中启用调试 {#host}

在创建目标窗口前调用 `zionjsEnableDevTools(1)`。创建后可以恢复先前的开关值，窗口会保留创建时的调试模式。按 F12 或从菜单调用 `int zionjsOpenDevTools(ZionJSWindow* window)`，已有检查器会被激活。请在窗口所属的 UI 线程调用。成功返回 1，窗口无效、未启用调试或资源缺失时返回 0，用 `zionjsGetLastError()` 获取原因。

如果你正在编写自己的宿主，先按 [C 宿主接入指南](bridge.html) 初始化窗口参数，再在 UI 线程创建窗口前打开开关。

```c
int previous = zionjsIsDevToolsEnabled();
zionjsEnableDevTools(1);
ZionJSWindow *window = zionjsCreateWindow(&options);
zionjsEnableDevTools(previous);
if (!window) {
    fprintf(stderr, "%s\n", zionjsGetLastError());
    return 1;
}
/* 也可从菜单调用。在 UI 线程执行，成功返回 1，失败返回 0。 */
if (window && !zionjsOpenDevTools(window))
    fprintf(stderr, "%s\n", zionjsGetLastError());
```

开关默认关闭，每个窗口只在创建时读取一次。开启后会增加源码标记、加载调试探针并绕过 HTML 缓存。它不会自动启动工具，也不会附加到已有进程。`options.preview = 1` 是独立的路径和缓存选项，允许使用绝对本地 XML 路径并关闭磁盘缓存。另见 [C API](api.html) 和 [构建与部署](release.html)。
