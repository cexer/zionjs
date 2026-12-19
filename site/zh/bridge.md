**C 宿主负责窗口和业务状态。** 这一章继续用 counter：先用 C 打开窗口，再让页面通过 `js-add` 请求宿主计数，宿主通过 `native-count` 把结果发回页面，最后说明多窗口、日志和如何测试宿主接入。查函数原型和返回值见 [C 接口参考](api.html)。

## 1. 用 C 打开 counter 窗口

把 SDK 的 `bin/` 复制到工程目录，保留其中的 DLL 和 `zionjs/` 资源树；`include/` 和 `lib/` 放在 `bin/` 旁。窗口和模板沿用[最小演示](index.html)的四个文件，放在 `app/` 下：

```xml
<window buttons="min|max|close" title="Counter" size="360x130" min="320x120">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

`app/components/counter/counter.zut` 把 `<counter>` 变成一个按钮：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      #{message}
    </button>
  </template>
</zui>
```

`main.c` 只需要创建窗口并运行消息循环即可先看到界面：

```c
#include <zionjs.h>
#include <stdio.h>

int main(void) {
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";

    ZionJSWindow* window = zionjsCreateWindow(&options);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

在 VS 2022 x64 本机工具命令提示符中编译并运行：

```bat
cl /nologo /utf-8 /std:c17 /Iinclude main.c lib\zionjs.lib /Febin\counter.exe
bin\counter.exe
```

`ZionJSWindowOptions` 先清零，再把 `size` 写成结构体大小。`entry` 默认相对 `zionjs.dll` 解析，所以 `app/app.xml` 要和 DLL 在同一目录树中。`zionjsCreateWindow` 读取并编译 XML 和模板后返回窗口句柄，页面尚未就绪；`zionjsRunWindow` 显示窗口、泵消息，正常关闭返回 `0` 并已释放窗口，出错返回 `-1`。失败后立即调用 `zionjsGetLastError()` 读取线程局部错误文本。

## 2. 页面调用宿主：js-add

保存 `app/app.js`，点击按钮时同步请求宿主加一：

```js
ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("js-add", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("native-count", function (value) {
        $("#total").text(value);
    });
});
```

`ZionJS.ready` 在语言表和页面运行时就绪后执行。`$("#add").on("click", ...)` 是普通 DOM 点击处理函数；点击后它调用 `ZionJS.call("js-add", {})`，这是页面 → C 宿主的同步通道：运行库把方法名 `"js-add"` 和 JSON 参数 `{}` 交给 `onWebCall`，页面等待回调返回。宿主在 `main.c` 中添加回调并保存计数：

```c
#include <zionjs.h>
#include <stdio.h>
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window, const char* method,
                                   const char* args, void* opaque) {
    if (strcmp(method, "js-add")) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "native-count", json) ? "true" : "false";
}

int main(void) {
    unsigned count = 0;
    ZionJSWindowOptions options = {0};
    options.size = sizeof options;
    options.entry = "app/app.xml";
    options.onWebCall = receive;
    options.opaque = &count;

    ZionJSWindow* window = zionjsCreateWindow(&options);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

`opaque` 是你在创建选项里放的上下文指针，框架原样传回给每个窗口回调；这里指向 `count`。`receive` 只处理 `"js-add"`，其他方法返回 `NULL`，页面的 `ZionJS.call` 会得到假值并记录错误。回调返回的字符串只借用至下一次调用，示例返回字符串字面量；需要动态构造返回值时，请让缓冲区保持有效。同步回调应尽快返回，耗时任务放到后台并在完成后确认窗口仍存活再回到 UI 线程投递结果。

## 3. 宿主向页面投递：native-count

上一步的 `receive` 在同步返回 `"true"` 之前调用 `zionjsPostToWeb(window, "native-count", json)`。它把事件名和 JSON 复制进队列并立即返回，不会打断当前同步调用；等 `ZionJS.call` 退栈后，队列中的 `native-count` 事件送达页面，触发：

```js
ZionJS.on("native-count", function (value) {
    $("#total").text(value);
});
```

页面收到的 `value` 是宿主发来的 JSON 解析结果；`ZionJS.on` 对同一文档的同一个事件名只保留一个处理器，多个消费者需要共享时在页面内部再分发。`zionjsPostToWeb` 返回 `1` 表示事件已入队，不是已送达。两个通道方向不要混：页面 → 宿主用 `ZionJS.call`/`onWebCall` 同步请求；宿主 → 页面用 `zionjsPostToWeb`/`ZionJS.on` 排队通知。

## 4. 多窗口、关闭与日志

所有窗口都在同一个 STA UI 线程创建和操作。创建多个窗口后逐个调用 `zionjsShowWindow`，最后只调用一次 `zionjsRunLoop`；最后一个窗口关闭后共享循环仍会等待消息，由宿主在有退出需要时调用 `zionjsQuitLoop`（可在其他线程调用），仍存活的窗口保持有效。请求正常关闭用 `zionjsCloseWindow`；明确释放仍存活的窗口用 `zionjsDestroyWindow`，不要在已经释放的句柄上继续操作。已有 Win32 消息循环的应用可以继续用自己的循环，但必须由 UI 线程派发 ZionJS 的消息。可参考 [ZTrayIt 的宿主代码](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)。

只关心某个窗口的 JavaScript 控制台时设置 `options.onConsole`；需要进程级日志时定义 `ZionJSOnLog` 回调并通过 `ZionJSLogOptions` 注册：

```c
static void __cdecl logLine(int level, const char* source, int line,
                            const char* message, void* opaque) {
    fprintf((FILE*)opaque, "[%d] %s:%d %s\n", level, source, line, message);
}
```

```c
ZionJSLogOptions logs = { ZIONJS_LOG_INFO, logLine, stderr };
if (!zionjsSetLogOptions(&logs)) return 1;
```

回调在产生日志的线程上同步执行，`source` 和 `message` 只在回调期间有效，需要保留时应在返回前复制。释放日志上下文前调用 `zionjsSetLogOptions(NULL)`。页面里用 `ZionJS.log("warning", "Missing value")` 或 `console.*` 上报。

## 5. 测试宿主集成

宿主接入至少要验证下面几件事：

- **正常路径：** 编译后点击 `+1`，数字从 `0` 变成 `1`，再次点击变成 `2`；确认方法名是 `js-add`，回传事件名是 `native-count`。
- **未处理方法：** 在页面脚本临时调用一个宿主不处理的名字，`onWebCall` 应返回 `NULL`，`ZionJS.call` 返回假值，页面能走错误分支。
- **失败读取：** 把 `entry` 改成不存在的 XML 或缺少模板，确认 `zionjsCreateWindow` 返回 `NULL`，随后调用 `zionjsGetLastError()` 拿到错误文本。
- **关闭路径：** 点击关闭按钮或调用 `zionjsCloseWindow` 后 `zionjsRunWindow` 正常返回 `0`；共享循环模式确认 `zionjsDestroyWindow` 释放后不再使用窗口句柄。
- **多窗口：** 同时打开两个窗口，每个窗口有独立的页面和计数，关闭其中一个不影响另一个；最后按宿主决定退出。
- **日志与控制台：** 打开 `onConsole` 或 `ZionJSLogOptions`，确认页面 `ZionJS.log`/`console.error` 能到达对应接收器。

仓库内的自动化检查同样覆盖这些路径：`python -B tests/smoke.py` 在真实 WKE 下检查原生窗口、桥接、语言和日志；`python -B site/check_examples.py` 会用本地 DLL/WKE 运行文档里的 counter 示例。它们会启动窗口，无人值守时应在独立测试会话中运行，避免抢占当前桌面焦点；桌面隔离细节见[构建、测试与发布](release.html)。

## 6. 接入检查表与完整参考

运行宿主前最后核对：

- **线程：** 所有窗口在同一 STA UI 线程创建和操作，消息循环也由它派发；只有 `zionjsQuitLoop`、`zionjsAlloc` 和 `zionjsFree` 可以在其他线程调用。
- **字符串与缓冲：** 统一 UTF-8；未特别说明均为借用。`zionjsPostToWeb` 会复制事件名和 JSON；`onWebCall` 返回串只在下一次回调/调用前有效；日志文本在回调结束前复制。
- **错误处理：** 检查 `NULL`、`0`、`-1` 返回值并立即读取 `zionjsGetLastError()`；页面用 `ZionJS.log` 或 `console.*` 上报，再经日志选项或 `onConsole` 接收。
- **生命周期：** `zionjsRunWindow` 正常关闭时已释放窗口，不要再次销毁；`zionjsShowWindow` + 共享 `zionjsRunLoop` 模式用 `zionjsDestroyWindow` 释放。句柄释放后不得继续使用。
- **参考：** [C 接口参考](api.html) 列出全部导出函数、结构体字段、回调和所有权规则；页面侧接口见 [JavaScript 接口参考](javascript.html)；模板语法见[模板语法参考](template-syntax.html)；构建、打包与发布见[构建、测试与发布](release.html)。
