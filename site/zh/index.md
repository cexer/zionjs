**先从一个最小的窗口开始。** 本页用四个短文件搭出计数器：XML 描述窗口，模板把 `message` 变成按钮文字，页面脚本把点击传给 C 宿主，宿主保存计数。

## 1. 先看窗口：app.xml

保存为 `app/app.xml`。它只用内置控件和一个小标签 `<counter>`。

```xml
<window buttons="min|max|close" title="Counter" size="360x130" min="320x120">
  <script src="app.js"/>
  <vlayout padding="12" spacing="8">
    <counter id="add" height="32" message="+1"/>
    <static id="total">0</static>
  </vlayout>
</window>
```

<!-- COUNTER_SHOT -->

`<static id="total">0</static>` 显示当前数字。`<counter id="add" message="+1"/>` 里的 `message="+1"` 会写入按钮文字；它为什么是按钮，由下一个模板决定。此时点击还没有反应，后面再加脚本和宿主。

## 2. 让 `<counter>` 变成按钮：counter.zut

保存为 `app/components/counter/counter.zut`。这是 `<counter>` 的完整模板。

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

`<template name="counter">` 告诉 ZionJS：所有 `<counter>` 标签都生成这个 `<button>`。`#{message}` 在编译模板时求值，把 XML 里的 `message="+1"` 填进按钮；`@{attributes}` 转发 `id="add"`、`height="32"` 等通用属性。所以 `<counter id="add" height="32" message="+1"/>` 生成 `<button type="button" id="add" height="32">+1</button>`。更多模板写法见[编写组件模板](templates.html)，完整语法清单见[模板语法参考](template-syntax.html)。

## 3. 加上页面行为：app.js

保存为 `app/app.js`。点击按钮时，页面同步调用宿主的 `js-add` 方法；宿主处理完再把 `native-count` 事件发回页面。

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

`$("#add").on("click", ...)` 是普通按钮点击事件。点击发生后，`ZionJS.call("js-add", {})` 在页面里同步向 C 宿主发出请求并等待返回；宿主随后调用 `zionjsPostToWeb(window, "native-count", json)`，这个排队事件才会触发 `ZionJS.on("native-count", ...)`，把新数字写入 `#total`。

## 4. 在 C 里保存计数：main.c

数字由宿主保存。保存为 `main.c`：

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

点击 `+1` 后，页面调用 `ZionJS.call("js-add", {})`；`receive` 让 `count` 加一，并调用 `zionjsPostToWeb(window, "native-count", json)`。这条排队消息触发页面上的 `native-count` 回调，更新 `#total`。`zionjsRunWindow` 显示窗口并处理消息，直到窗口关闭。

## 运行

在源码仓库中，用 VS 2022 x64 命令提示符运行 `examples\counter\build.cmd`，再启动 `build\counter\counter.exe`。同样的四个文件就在 [examples/counter](examples/counter/)。

## 下一步

- 理解整体设计：[概念与架构](concepts.html)
- 继续用 counter 学模板和组件：[编写组件模板](templates.html) · [在业务中接入组件](components.html)
- 把 counter 接到 C 宿主并测试：[C 宿主集成与测试](bridge.html)
- 查完整语法和 API：[模板语法参考](template-syntax.html) · [JavaScript 接口参考](javascript.html) · [C 接口参考](api.html)
- 用 [zdevtools](zdevtools.html) 拾取控件、试改属性和样式
