**C 宿主负责窗口和业务状态。** XML 声明要显示哪些控件，JavaScript 处理用户输入并调用宿主。下面先用 C 打开一个窗口，再让页面和宿主双向通信。查函数原型、参数和返回值可直接打开 [C 接口参考](api.html)。

## 概念：一个所有者、两个通道

ZionJS 刻意让宿主保持小而明确。写代码前先划定责任边界：

| 关注点 | 所有者 | 规则 |
| --- | --- | --- |
| 窗口创建、显隐、消息循环 | C 宿主 | 调用 `zionjsCreateWindow`；用 `zionjsRunWindow` 或 `zionjsShowWindow` + `zionjsRunLoop` 显示/运行；不要阻塞 UI 线程 |
| 业务数据与命令 | C 宿主 | 在 `onWebCall(window, method, args_json, opaque)` 中同步返回 JSON 或 `NULL`；返回串只借用至下次调用 |
| 页面行为与接线 | 页面 JavaScript | 写在 `ZionJS.ready` 内；命令/查询用 `ZionJS.call(method, args)`，接收宿主推送用 `ZionJS.on(event, fn)` |
| 宿主 → 页面推送 | C 宿主 | `zionjsPostToWeb(window, event, json)` 复制字符串并排队；返回 1 表示已入队，不是已送达 |
| 生命周期与清理 | C 宿主 | 用 `zionjsCloseWindow` 请求关闭或 `zionjsDestroyWindow` 释放；`zionjsRunWindow` 正常返回时已释放该窗口，不要再次销毁 |

下面五步按这个顺序搭出完整程序：打开窗口、JS 调用 C、C 推送事件、多窗口与日志，最后用参考页查其余全部函数。

## 1. 用 C 打开窗口

将 SDK 中的 `bin/` 复制到工程目录，保留其中的 DLL 和 `zionjs/` 资源。把 `include/` 和 `lib/` 放在 `bin/` 旁。先将下面的窗口保存为 `bin/app/app.xml`。

```xml
<window title="Hello" size="480x320" buttons="close">
  <static>Hello, ZionJS</static>
</window>
```

在工程根目录创建 `main.c`。下面是可直接编译的完整程序。

```c
#include <stdio.h>
#include <zionjs.h>

int main(void) {
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";

    ZionJSWindow *window = zionjsCreateWindow(&options);
    if (!window) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    if (zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

在 VS 2022 的 x64 本机工具命令提示符中，从工程根目录执行以下命令。窗口显示“Hello, ZionJS”，点击关闭按钮后程序退出。

```bat
cl /nologo /utf-8 /std:c17 /Iinclude main.c lib\zionjs.lib /Febin\hello.exe
bin\hello.exe
```

### 逐个理解调用过程

1. `ZionJSWindowOptions` 保存创建参数。先清零，再把结构体的字节数写到 `size`。`entry` 默认相对 `zionjs.dll` 解析。设 `preview = 1` 时传入本地 XML 绝对路径，只在内存中预览。
2. `zionjsCreateWindow` 读取 XML，启动 WKE。成功时返回代表窗口的句柄，失败时返回 NULL。
3. `zionjsRunWindow` 显示窗口并启动消息循环。正常关闭返回 0，框架已经释放窗口，不要再销毁一次。出错返回 -1。
4. `zionjsGetLastError` 返回当前线程的错误字符串。调用失败后立即读取。

## 2. 从 JavaScript 调用 C

将 `app.xml` 改成下面的版本，在同目录新增 `app.js`。点击按钮后，页面请 C 宿主把计数加一。

```xml
<window title="Counter" size="480x320" buttons="close">
  <script src="app.js"/>
  <vlayout padding="16" spacing="8">
    <pushbutton id="add" height="30">+1</pushbutton>
    <static id="total">0</static>
  </vlayout>
</window>
```

在 `main` 前添加下面的回调，同时引入 `<string.h>`。页面调用宿主时，同步传入方法名和 JSON 参数。返回 NULL 表示宿主没有处理这个方法。

```c
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window,
        const char* method, const char* args_json, void* opaque) {
    if (strcmp(method, "increment") != 0) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "count", json) ? "true" : "false";
}
```

在 `main` 中调用 `zionjsCreateWindow` 之前插入下面三行。计数变量由宿主管理，在整个消息循环期间都有效。框架把 `opaque` 原样传给该窗口的回调。

```c
unsigned count = 0;
options.onWebCall = receive;
options.opaque = &count;
```

## 3. 从 C 向页面投递事件

把下面的代码写入 `app.js`。先订阅事件，再绑定按钮。用前面的命令重新编译，点击 **+1**。

```js
ZionJS.ready(function () {
    var total = $("#total");
    ZionJS.on("count", function (value) {
        total.text(value);
    });
    $("#add").on("click", function () {
        var queued = ZionJS.call("increment", {});
        if (!queued) ZionJS.log("error", "Could not queue count");
    });
});
```

第一次点击产生两个结果。C 将事件放进队列后，`ZionJS.call` 同步得到布尔值 `true`。稍后 `count` 监听器收到数字 `1`，更新画面。`zionjsPostToWeb` 会复制事件名和 JSON，所以可以传入栈上的 `json` 数组。回调本身返回的字符串则需在返回后保持有效，示例使用字符串常量，也可以使用由宿主保存到下次调用的缓冲区。

回调要尽快返回。耗时任务可以放到后台执行，完成后切回 UI 线程，确认窗口仍存活，再投递结果。

## 4. 多窗口与退出

在同一个 STA 线程中创建所有窗口。逐个调用 `zionjsShowWindow`，然后只调用一次 `zionjsRunLoop`。最后一个窗口关闭后，共享循环仍会等待消息。宿主决定退出时调用 `zionjsQuitLoop`，它可以在其他线程调用，并保留尚未关闭的窗口。

请求正常关闭时用 `zionjsCloseWindow`。明确释放仍存活的窗口时用 `zionjsDestroyWindow`。已有 Win32 消息循环的应用可以继续使用自己的循环，需要派发整个 UI 线程的消息。参阅 [ZTrayIt 的宿主代码](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)。

## 5. 接收诊断日志

只关心某个窗口的 JavaScript 控制台时使用 `options.onConsole`。要接收进程级日志，先在 `main` 前定义以下回调。

```c
static void __cdecl logLine(int level, const char* source, int line,
                            const char* message, void* opaque) {
    fprintf((FILE*)opaque, "[%d] %s:%d %s\n", level, source, line, message);
}
```

在创建窗口前注册。最低日志级别可以用 DEBUG、INFO、WARNING、ERROR 对应的常量指定。回调在产生日志的线程上同步执行，需保留的文字应在回调结束前复制。

```c
ZionJSLogOptions logs = { ZIONJS_LOG_INFO, logLine, stderr };
if (!zionjsSetLogOptions(&logs)) return 1;
```

释放日志上下文前调用 `zionjsSetLogOptions(NULL)`。全部函数的原型和返回值见 [C 接口参考](api.html)。

## 6. 宿主接入检查表与完整参考

运行宿主前核对以下约束：

- **线程：** 所有窗口在同一 STA UI 线程创建和操作；该线程负责派发全部消息（包括隐藏计时器窗口）。只有 `zionjsQuitLoop`、`zionjsAlloc`、`zionjsFree` 可在其他线程调用。
- **字符串与缓冲：** 字符串统一 UTF-8；未特别说明均为借用。`zionjsPostToWeb` 会复制事件名与 JSON；`onWebCall` 返回串只在下一次回调/调用前有效；日志消息须在回调内复制。
- **错误处理：** 检查 `NULL`/`0`/`-1` 返回值并立即调用 `zionjsGetLastError()`（线程局部）。页面内用 `ZionJS.log(level, message)` 或 `console.*` 记录，再通过 `ZionJSLogOptions`/`onConsole` 接收。
- **生命周期：** `zionjsRunWindow` 正常关闭时释放窗口；`zionjsShowWindow` + 共享 `zionjsRunLoop` 模式用 `zionjsDestroyWindow` 释放并安排 `zionjsQuitLoop` 停止循环。句柄释放后不得再用。
- **参考范围：**[C 接口参考](api.html) 列出全部导出函数（窗口生命周期、事件/诊断、模板/缓存解析、宿主句柄、语言、内存）、所有结构体/回调字段及所有权表；页面侧接口见 [JavaScript 与组件 API](javascript.html)；构建与分发见[构建、测试与发布](release.html)。
