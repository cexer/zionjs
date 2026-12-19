**先从一个最小的窗口开始。** 本页用四个短文件搭出计数器示例：XML 描述窗口，模板把 `+1` 变成按钮，页面脚本把按钮接到 C 宿主，宿主保存计数。

## 1. 先看窗口：app.xml

保存为 `app/app.xml`。它只用内置控件和一个很小的自定义标签 `<counter>`。

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

<!-- COUNTER_SHOT -->

上面的 XML 会渲染出这个窗口。`<static id="total">0</static>` 显示当前数字；`<counter id="add">+1</counter>` 之所以看起来是按钮，是因为下一个文件里的模板。此时点击按钮还没有反应，后面再加脚本和宿主。

## 2. 让 `<counter>` 变成按钮：counter.zut

保存为 `app/components/counter/counter.zut`。这是 `<counter>` 背后的完整模板。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{attributes}>
      {{ children() }}
    </button>
  </template>
</zui>
```

`@{attributes}` 把 `id="add"`、`height="32"` 等通用属性复制到 `<button>` 上；`{{ children() }}` 把标签内的 `+1` 插进去。因此 `<counter id="add" height="32">+1</counter>` 生成 `<button type="button" id="add" height="32">+1</button>`。完整模板语法见[模板编写](templates.html)。

## 3. 加上页面行为：app.js

保存为 `app/app.js`。它响应点击、请求宿主计数，并在宿主回传新数字时更新界面。

```js
ZionJS.ready(function () {
    $("#add").on("click", function () {
        if (!ZionJS.call("increment", {})) ZionJS.log("error", "Post failed");
    });
    ZionJS.on("count", function (value) {
        $("#total").text(value);
    });
});
```

这三处调用容易混淆，下表说明各自由谁触发、往哪个方向传递：

| 代码 | 触发者 | 方向 | 作用 |
| --- | --- | --- | --- |
| `$("#add").on("click", ...)` | 用户点击 `+1` | 页面内部的 DOM 事件 | 执行点击处理函数 |
| `ZionJS.call("increment", {})` | 在点击处理函数内调用 | 页面 → C 宿主，同步 | 请求宿主加一，并等待宿主的返回值 |
| `ZionJS.on("count", ...)` | C 宿主调用 `zionjsPostToWeb(window, "count", ...)` | C 宿主 → 页面，排队投递 | 收到新数字并写入 `#total` |

## 4. 在 C 里保存计数：main.c

数字由宿主保存。保存为 `main.c`：

```c
#include <zionjs.h>
#include <stdio.h>
#include <string.h>

static const char* __cdecl receive(ZionJSWindow* window, const char* method,
                                   const char* args, void* opaque) {
    if (strcmp(method, "increment")) return NULL;
    unsigned* count = (unsigned*)opaque;
    char json[32];
    snprintf(json, sizeof json, "%u", ++*count);
    return zionjsPostToWeb(window, "count", json) ? "true" : "false";
}

int main(void) {
    unsigned count = 0;
    ZionJSWindowOptions opts = {0};
    opts.size = sizeof opts;
    opts.entry = "app/app.xml";
    opts.onWebCall = receive;
    opts.opaque = &count;
    ZionJSWindow* window = zionjsCreateWindow(&opts);
    if (!window || zionjsRunWindow(window) != 0) {
        fprintf(stderr, "%s\n", zionjsGetLastError());
        return 1;
    }
    return 0;
}
```

点击 `+1` 后，页面调用 `ZionJS.call("increment", {})`；`receive` 让 `count` 加一并调用 `zionjsPostToWeb(window, "count", json)`。这条排队消息触发 `ZionJS.on("count", ...)` 回调，更新 `#total`。`zionjsRunWindow` 显示窗口并处理消息，直到窗口关闭。

## 运行

在源码仓库中，用 VS 2022 x64 命令提示符运行 `examples\counter\build.cmd`，再启动 `build\counter\counter.exe`。同样的四个文件就在 [examples/counter](examples/counter/)。

## 下一步

- 理解整体设计：[概念与架构](concepts.html)
- 编写模板与可复用控件：[模板编写](templates.html) · [组件与业务接入](components.html)
- 调整外观、多语言或查完整 API：[主题与适配](themes.html) · [多语言](locale.html) · [C 接口参考](api.html) · [JavaScript 与组件 API](javascript.html)
