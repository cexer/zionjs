# C 调用与 ZUT 模板

[JavaScript API 参考](https://cexer.github.io/zionjs/zh/javascript.html) · [组件参数和事件](https://cexer.github.io/zionjs/zh/window.html)


## 第一个窗口

在 bin/app 下放入 first.xml：

```xml
<window title="第一个窗口" size="820x510" min="580x390" max="1200x900">
  <vlayout padding="16" spacing="8">
    <static height="24">Hello, ZionJS</static>
    <editbox placeholder="输入文字" height="28" />
  </vlayout>
</window>
```

以下代码可作为独立的 Windows 控制台 C 程序，编译输出到 bin。它不需要 LuaJIT 头文件。

```c
#include "zionjs.h"
#include <stdio.h>
int main(void) {
    ZionJSWindowOptions opt = {0};
    opt.size = sizeof opt;
    opt.entry = "app/first.xml";
    ZionJSWindow *w = zionjsCreateWindow(&opt);
    if (!w) { fprintf(stderr, "%s\n", zionjsGetLastError()); return 1; }
    int rc = zionjsRunWindow(w);
    if (rc) fprintf(stderr, "%s\n", zionjsGetLastError());
    return rc != 0;
}
```

在 VS x64 开发者命令行执行
```bat
cl /nologo /utf-8 /Iinclude first.c lib\zionjs.lib /Fe:bin\first.exe
```

## C ABI 1.0

导出函数使用小驼峰，类型使用大驼峰。所有接口为 C 链接、__cdecl、UTF-8。首次正式发布前，ZIONJS_ABI_VERSION 固定为 1.0。开发版本之间仍可能有接口差异，请配套使用同一次构建的头文件、导入库和 DLL。ZionJSWindowOptions 包含 size（传 sizeof）、entry（相对 DLL 目录）、onWebCall（ZionjsOnWebCall 类型）、opaque 和可选 onConsole。opaque 是宿主管理的透传指针，可为 NULL。框架只把指针原值传给对应窗口的回调，不解引用、不释放。宿主应保证所指对象在回调期间有效。

### 日志

`zionjsSetLogOptions` 配置进程内所有窗口和独立模板解析的日志，默认关闭。返回 1 表示设置成功。非法级别返回 0 并保留原设置。传 NULL 或把 callback 设为 NULL 可关闭日志。

```c
#include "zionjs.h"
#include <stdio.h>

static void __cdecl onLog(int level, const char* source, int line,
                          const char* message, void* opaque) {
    fprintf((FILE*)opaque, "[%d] %s:%d %s\n", level, source, line, message);
}

void enableLogs(void) {
    ZionJSLogOptions opt = { ZIONJS_LOG_INFO, onLog, stderr };
    zionjsSetLogOptions(&opt);
}
```

level 为最低输出级别。例如 INFO 会收到 INFO、WARNING、ERROR。

| 常量 | 值 | 典型消息 |
| --- | --- | --- |
| ZIONJS_LOG_DEBUG | 0 | 组件加载、模板渲染、缓存读写、资源大小与耗时、语言查询、消息入队与投递 |
| ZIONJS_LOG_INFO | 1 | 语言包加载与切换、窗口创建与销毁、WKE 启停及页面就绪、消息循环进入和退出 |
| ZIONJS_LOG_WARNING | 2 | 缓存过期或损坏、写缓存失败、未处理的 Web 调用、被拒的桥接请求 |
| ZIONJS_LOG_ERROR | 3 | 无效参数、解析失败、缺少资源、窗口创建失败、页面错误、消息循环异常 |

回调在产生日志的线程上同步执行。source 是源文件名，line 是行号，message 是未附加换行的 UTF-8 文本。框架抛出的异常保留抛出位置。字符串仅在调用期间有效。异步处理时宿主要先复制。框架不会自动写文件。常规消息收发只记录名称和长度，错误文本可能包含路径和应用提供的错误信息。

配置按值复制，opaque 原样作为第五个参数传回。回调在锁外执行，可以从回调内关闭日志；同一线程的递归日志会被抑制。宿主须保证回调函数与 opaque 在所有在途调用结束前有效。请勿在日志回调里操作窗口、嵌套消息循环或执行耗时任务。

### 前端与控制台日志

```js
ZionJS.log("页面已就绪");                         // INFO，来源 web，行号 0
ZionJS.log("warning", "未设置标题", "view.js", 23);
console.info("当前页", {page: "hello"});
```

- `ZionJS.log(level, message, source?, line?)` 通过框架日志回调输出，遵守 zionjsSetLogOptions 的最低级别。level 可传 0–3 或大小写均可的 DEBUG、INFO、WARNING、ERROR。返回 true 仅表示参数有效并提交给框架，未启用或被过滤时不会写文件。
- `ZionJSWindowOptions.onConsole` 是可选的窗口级回调，类型为 `ZionJSOnConsole`。回调签名为 `void (ZionJSWindow* window, int level, const char* source, int line, const char* message, void* opaque)`。opaque 和 onWebCall 使用相同的窗口上下文，字符串只在回调期间有效。请将选项结构体清零后设置 size。
- 本版 WKE 提供 wkeOnConsoleMessage。为避免重复投递，框架仍由 native.js 在页面层保留并转发 console.debug、log、info、warn、error 和失败的 assert。来源为相应的方法名，行号不可用时为 0。多参数按空格分隔，对象尽量转成 JSON。此接口不涵盖 WKE 内部网络、CSS 诊断或框架脚本执行前的消息。
- 两个通道独立，不触发 onWebCall，也不自动互相转发。测试宿主把它们写到同一个按日期追加的日志，控制台消息附带窗口句柄。

### 跨 DLL 内存

- `void* zionjsAlloc(size_t bytes)` 从进程堆申请未初始化的字节缓冲区，调用方持有。大小为 0 或申请失败时返回 NULL，可读 zionjsGetLastError()。
- `void zionjsFree(void* memory)` 仅用于释放上面函数返回的原始指针，NULL 可安全传入。允许跨线程申请和释放，不依赖窗口或消息循环。调用方负责同步，确保没有读写者后再释放一次。不可用 free、delete 或其他分配器混用。
- zionjsPostToWeb 返回前已复制输入。ZionjsOnWebCall 的返回字符串由宿主保管到下次回调，源码仓库中的 tests/main.c 在宿主退出时统一释放。框架不会自动接管调用方提供的指针。
- 模板解析结果、错误文本、缓存状态、窗口和 LuaJIT/WKE 句柄都是借用值，不能传给 zionjsFree。

```c
char *payload = zionjsAlloc(3);
if (payload) {
    payload[0] = '{';
    payload[1] = '}';
    payload[2] = 0;
    int queued = zionjsPostToWeb(w, "refresh", payload);
    zionjsFree(payload);
    if (!queued) fprintf(stderr, "%s\n", zionjsGetLastError());
}
```

### 窗口声明

- `buttons="min|max|close"` 显示三个系统按钮。可以只写其中一部分，如 `buttons="close"`。省略或写空字符串时显示无标题栏面板。
- `draggable` 默认开启。无标题栏时在顶部预留 8 像素拖动带。设为 false 后移除拖动带并关闭标题拖动。
- `resizable` 默认开启。设为 false 禁用边框缩放，最大化由 max 按钮独立控制。
- `icon="gallery.png"` 相对 XML 读取本地 .png 或 .ico，最大 1 MiB。空值表示不设置自定义图标。
- `theme="win98"` 为默认主题，`theme="winxp"` 选择 XP 蓝色主题，`theme="modern"` 选择现代主题。运行时也可调用 `ZUI.theme("winxp")`。

```xml
<window theme="modern" draggable="true" resizable="false" buttons="">
  <static>拖动顶部移动面板，按 Alt+F4 关闭。</static>
</window>
```

窗口的 size、min、max 使用两个正整数表示逻辑像素，宽高之间用 x 分隔。省略时初始尺寸为 840×560，最小尺寸为 400×300，不设额外的最大尺寸。各维声明值上限为 8192；显式初始尺寸须在上下限之间，省略 size 时按上下限调整默认尺寸。最大化还受显示器工作区限制。子控件仍使用 width、height。

省略 theme 时加载 bin/zionjs/themes/win98.css，与 theme="win98" 相同。theme="modern" 加载同目录的 modern.css。自定义主题如 theme="ink" 对应 ink.css。可添加自己的 CSS 文件，名称允许英文字母、数字、下划线和连字符，末尾的 .css 可省略。加载顺序为 ui.css、组件基础、主题基础、组件主题、应用样式。组件在 ZUT 顶层通过 style 的 for、src 和可选 theme 显式引用外部 CSS。资源相对声明所在的 ZUT。修改主题 CSS 无需清 HTML 缓存。JS 可调用 ZUI.theme("win98") 或 ZUI.theme("modern")。标题栏命中区域随实际 DOM 位置同步。

### 生命周期

所有窗口都在同一个 STA 线程上操作。zionjsQuitLoop 可由其他线程调用。循环不可嵌套。宿主应持有 DLL 直到所有窗口销毁。不要在应用回调里手动泵消息。

| 接口 | 行为 |
| --- | --- |
| zionjsEnableDevTools | 在 UI 线程设置新窗口的调试模式，默认关闭。启用时采集源码标记和控件事件，绕过 HTML 缓存。已有窗口不变。 |
| zionjsOpenDevTools | 在 UI 线程为已启用调试的窗口打开或激活检查器，等同 F12。成功返回 1，失败返回 0。详见 [调试工具](zdevtools.md)。 |
| zionjsIsDevToolsEnabled | 返回新窗口的默认调试状态，0 为关闭，1 为开启。 |
| zionjsGetVersion | 返回 ZIONJS_ABI_VERSION（0x00010000），高 16 位为主版本，低 16 位为次版本 |
| zionjsCreateWindow | 创建隐藏窗口。失败返回 NULL |
| zionjsShowWindow | 请求显示指定窗口，首次在页面就绪后显示，不启动循环 |
| zionjsRunWindow | 请求显示指定窗口并处理整个 UI 线程的消息。目标窗口关闭时自动释放并返回 0。不要重复销毁 |
| zionjsRunLoop | 只运行共享消息循环，不主动显示窗口，支持零个或多个窗口 |
| zionjsQuitLoop | 退出当前循环，唤醒等待线程，不销毁仍在使用的窗口。没有运行中的循环返回 0 |
| zionjsCloseWindow | 异步向窗口投递关闭请求 |
| zionjsDestroyWindow | 主动销毁。若在原生消息回调中调用，则等回调退栈再释放。不可复用销毁后的指针 |
| zionjsPostToWeb | 入队复制事件名和 JSON，页面就绪后执行，成功返回 1 |
| zionjsGetCacheState | 返回 hit、written 或 memory，窗口销毁前查询 |
| zionjsGetLastError | 线程局部借用的错误文本，及时复制 |

两个 run 函数正常返回 0，错误返回 -1。显式退出循环或收到 WM_QUIT 后，仍存活的窗口由宿主负责销毁。共享循环不会因为最后一个窗口关闭而自动停止。源码仓库中 tests/main.c 的 --multi 演示了宿主如何制定最后一个窗口关闭时退出的策略。若只需一个窗口，直接用上面的单窗口示例。

### 句柄与模板

- zionjsGetHwnd(w) 返回借用的 HWND，zionjsGetWebView(w) 返回对应的 wkeWebView*，可配合 include/wke.h 和 lib/wke.lib 使用。不要替换框架的客户端回调或自行初始化、关闭 WKE。
- zionjsGetLuaState(w) 返回真实 lua_State*。不同窗口各持有一个。未命中缓存时，该状态用于执行模板；命中时也会初始化相同的基础库。框架使用 base、string、table 和 jit。调用者恢复自己使用的 Lua 栈，不得 lua_close 借用的状态。三个借用句柄都只在窗口存活时有效。
- zionjsParseTemplate(xml) 接收单个 XML 根元素，支持传入窗口或组件。zionjsParseTemplateFile(entry) 从相对 DLL 的文件读取。两者使用独立的临时 Lua 环境和本地组件，返回 UTF-8 HTML（保留资源引用），不加载 WKE，不创建窗口，不写缓存。失败返回 NULL，成功返回值在同线程下次解析前有效，不得 free。

```c
const char *html = zionjsParseTemplate("<static>Hello</static>");
if (html) puts(html);
else fprintf(stderr, "%s\n", zionjsGetLastError());
```

## 多语言

在应用 UI 线程加载并选择语言。语言表保留在运行时内，关闭窗口也不会卸载它们。相对路径以 zionjs.dll 所在目录为基准，亦可传入 UTF-8 绝对路径。下面是示例宿主的调用顺序。

```c
if (!zionjsLoadTranslateTable("tests/zh_CN.xml") ||
    !zionjsLoadTranslateTable("tests/en_US.xml") ||
    !zionjsSetTranslateLanuage("zh_CN")) {
    fprintf(stderr, "%s\n", zionjsGetLastError());
    return 1;
}
const char *current = zionjsGetTranslateString("hello.greet", "Greet", NULL);
const char *english = zionjsGetTranslateTable("en_US");
```

- `zionjsLoadTranslateTable(path)` 读取一张语言表。加载和切换成功返回 1，失败返回 0。加载不会自动选中。已加载的同名表被整表替换，解析失败则保留原表。
- `zionjsSetTranslateLanuage(lang)` 按此拼写导出。切换到未加载的语言时使用已加载的 en_US。两者均不可用则返回失败并保留当前语言。重复选择相同语言不重复通知。
- `zionjsGetTranslateTable(lang)` 返回完整的 UTF-8 JSON 键值对象，例如 `{"hello.greet":"Greet"}`，指定语言未加载则使用 en_US，两者均不可用才返回 NULL。NULL 或空语言名使用当前表。
- `zionjsGetTranslateString(key, fallback, lang)` 指定语言未加载时查 en_US，不改变当前选择。C 传 NULL 表示当前语言，C++ 可以省略最后一个参数。未命中则返回 fallback，fallback 为 NULL 时返回 key。空译文有效。两种查询的返回值均为借用字符串，需要长期使用请及时复制，不得用 zionjsFree 释放。

语言文件沿用 Lang/Strings/S。语言标识优先取 Lang 的 name，缺省取文件名。zh-CN 和 zh_CN 等价。重复键、空表和无效 XML 会报错。文本支持 XML 实体、CDATA 和换行。

```xml
<Lang name="zh_CN">
  <Strings>
    <S key="hello.greet">发送问候</S>
  </Strings>
</Lang>
```

```js
ZionJS.ready(function () {
    var live = ZI18N.get("hello.greet", "Greet");       // 每次访问原生 C 接口
    var local = ZI18N.text("hello.greet", "Greet");          // 只读 JS 缓存
    var english = ZI18N.table("en_US");         // 独立 JS 对象或 null
    ZionJS.on("languageChanged", function (lang) {
        // 更新脚本生成的动态文案。此时当前词表和声明式控件已同步。
    });
});
```

ZI18N.get 的第三个参数也可指定语言。实时查询和整表查询都是框架内置桥接方法，不触发宿主的 onWebCall。语言切换立即改变原生查询结果，再通过窗口消息队列通知页面。每个窗口在 ready 前及切换时各取一次当前表，重新翻译 i18n、placeholder、tooltip 和窗口按钮，再触发 languageChanged 和排版。不会重新加载文档。ZI18N.init 可提供页面本地缺省词条，原生表优先；JS 本地词条不影响原生实时查询。

## 组件与运行时

[定义组件与运行时](https://cexer.github.io/zionjs/zh/components.html) 给出完整的双实例示例。应用用 XML 传参，通过 jQuery 订阅事件。`$gridbox("#files")` 与 `$("#files").gridbox` 访问同一个表格实例。`.dom` 返回它的 jQuery 根节点，`.dom[0]` 取原生元素。

`ZUI.install(fn)` 立即调用 fn 并传入本页的 ZUI。`ZUI.component(name, definition)` 登记组件行为。每个根节点首次挂载时调用 `mount(dom)`，返回公开接口。同类组件共享的数据和方法放在 `ZUI.组件名` 下，例如 `ZUI.gridbox.dragOwner` 和 `ZUI.gridbox.cancelDrag()`。单个实例的状态放进挂载闭包或实例的 `this`。`ZUI.update` 按需传入变更，`ZUI.unmount` 在移除节点前释放订阅。模板、事件及模块的分工见[组件开发章节](../site/zh/components.md)。

### 列表和表格就地编辑

在隐藏的 `<panel hidden="true">` 中放一个 `<editbox id="rename"/>`。多个列表和表格可以共用这个单行编辑框。列表项用 `<item><pushbutton field="name" command="select"/></item>`，表格则在列上声明 `field="name"`。

```js
$listbox("#folders").rows([{name:"Work"}], {
    editor:"#rename",
    editable:"name",
    onEdit:function (record, field, previous) {
        ZionJS.log(previous + " -> " + record[field]);
    }
});
```

双击指定字段进入编辑。回车或失焦会更新记录和显示文字，然后调用 `onEdit`。Esc、空白输入或内容未变时保留原值。示例只更新内存中的数据，持久化由应用处理。参见 `bin/tests/gallary.js`。

## 页面与宿主

在 window 下直接声明 `<style src="first.css"/>` 和 `<script src="first.js"/>`，也可在节点内写文本或 CDATA。窗口直属的 src 样式进入 head，直属的 src 脚本在框架脚本之后执行。内联正文在原位置输出。应用脚本和样式相对 XML 文件，框架资源使用保留的 zionjs/ 前缀。使用简单本地文件名，不要使用远程地址或上级路径。

```js
ZionJS.ready(function () {
    var info = ZionJS.call("host.info", {});
    ZionJS.on("progress", function (data) {
        $("#status").text(data.message);
    });
});
```

ZionJS.call 会同步调用 opt.onWebCall(window, method, args_json, opaque)，将其返回的 JSON 解析为 JS 值。method 和 args_json 只在回调期间有效。返回值由宿主持有，至少保留至下一次回调，不能返回栈指针。未知方法可返回 NULL，框架返回错误对象。避免阻塞 UI 线程。示例中的 host.info 由源码仓库中的 tests/main.c 提供。如果自己的页面使用上面的 progress 监听，需声明 id="status" 的控件。

宿主调用 zionjsPostToWeb 时，事件名和 JSON 字符串均在返回前按内容复制，可立即修改、复用或释放调用方缓冲区。只在 UI 线程调用。返回 1 只表示已入队，窗口在投递前销毁或页面没有监听器时不会收到。投递由页面 ZionJS.on 处理，不直接触发宿主 onWebCall。只有页面显式调用 ZionJS.call 请求宿主命令时才会回调，框架内部命令由框架自己处理。opaque 是原样传递的指针，所指对象不会被复制。

原生端调用 zionjsPostToWeb(w, "progress", "{\"message\":\"OK\"}")。ZUI.theme("win98") 切换经典主题，ZUI.theme("modern") 切回普通主题。修改内容后可调用 ZUI.layout()。编辑器剪贴板、系统按钮和主题命令由框架处理。更多用法见 bin/tests 下的 XML 和脚本。

## 模板与布局

窗口用内部 vlayout 排列标题栏和无边框内容 panel。业务 XML 自行选择 hlayout、vlayout 或其他布局。panel 默认无边框，border="true" 使用当前主题的标签页边框。

- window 自带标题栏。panel 是容器，布局由 hlayout、vlayout、autolayout 分别负责。横排读取子项 width，竖排读取 height，默认填满，auto 按内容，裸数字为像素，比例写成 32%。
- AutoLayout 用 layout 属性或 script language="vfl" 定义约束，子项按直属 name 关联。间距写在 VFL 中。缺少求解器或约束错误会直接报错。
- ZUT 的模板正文中用 #{expr} 转义输出，{{ ... }} 和 {% ... %} 等价，均执行 Lua 语句且不自动输出返回值，{{ children() }} 按顺序展开文本与控件，@{attributes} 转发公共属性。
- 属性独占值 ?{expr} 在 false 或 nil 时省略该属性。if="?{expr}" 决定是否输出整个元素，条件为假时该元素的其他表达式也不会执行。数字零和空字符串为真。脚本和样式正文按原文输出。
- 宿主可以自行 luaL_newstate，使用独立 Lua 状态。不要把宿主的任意 Lua 求值能力暴露到 JS。示例只在宿主中执行固定算式。

## Windows 显示语言

`const char* zionjsGetOSLanguage(void)` 返回当前用户的 Windows 显示语言，使用下划线分隔，如 zh_CN、zh_TW 或 fr_FR。查询失败返回 en_US。返回值借用至本线程下次调用，不能释放。它不会修改应用的翻译表。示例将中文映射到 zh_CN，其余使用 en_US。

### 本地预览

ZionJSWindowOptions.preview 默认为 0，按 DLL 目录解析相对入口。显式设置为 1 时，entry 必须是可信本地 XML 的绝对路径，依赖资源仍限制在 XML 所在目录及其子目录内，框架资源继续使用 DLL 旁的 zionjs 目录。此模式不会读取或写入 HTML 缓存。tests.exe 在收到拖放时使用这个模式，每份有效文档创建独立窗口，最后一个窗口关闭时退出。

## XML 和 ZUT

[中英文模板手册](https://cexer.github.io/zionjs/zh/templates.html)包含原生 HTML 混写、局部子标签和条件表达式示例。请使用同版 DLL 和资源。

业务 XML 中使用 window、static、pushbutton、checkbox、editbox、dropbox、imagebox、messagebox、gridbox 和 menubox。布局和容器使用 hlayout、vlayout、panel 等标签。ZUT 双花括号只执行 Lua 语句，表达式输出用 #{expr}。

- gridbox 下写 column 和 row，row 下写 cell。静态行直接输出，动态表格继续用 column 声明字段并调用 gridbox 实例的 rows 方法 绑定记录。
- listbox 下的 item 定义一条可重复的行模板。dropbox 下的 item 表示单个选项，也可写原生 option。menubox 下按顺序声明 item 和 separator。tab 必须位于 tabstrip 内。
- editbox 省略 multiline 时为单行输入。multiline="true" 时可编辑版本生成 textarea；同时设 readonly="true" 时复用支持选择复制的 pre，读取或更新 textContent。单行只读用 readonly="true"。
- 同一份 XML 中可以混排 HTML 文本、原生元素和组件。标签要闭合，特殊字符使用 XML 转义或 CDATA。脚本、样式正文和事件属性保留原文。ZUT 定界符只在 .zut 文件中求值。XML 属性是字符串，模板中的布尔条件应显式比较，例如 disabled="?{disabled=='true'}"。
- 文件入口会读取 XML 同目录下的 components/ 及其一级子目录中的 .zut 文件，作用范围是该目录的窗口。每份 .zut 的顶层 template、script 正文直接按原文读取，不加 CDATA。外层使用 XML 声明和唯一的 `<zui>` 根节点，至少有一个 `<template name="…">` 的名称对应文件名，私有模板可以写在它前面。其余模板可以同级声明，默认实例也直接写在根下并提供唯一的 id。覆盖原生元素时在定义上写 override="true"，用 html:select 绕过覆盖。字符串解析接口没有应用目录，只读取框架目录。只加载可信的 XML 及相邻模板。
- 使用 {{ slot("scripts") }} 定位插槽，用 {{ place("scripts","once",function() }}...{{ end) }} 追加内容。同名槽内非空标识去重。不要重复输出同一份正文，{{ children() }} 已包含混合文本。
