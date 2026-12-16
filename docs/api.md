# C 调用与 ZUT 模板

## 第一个窗口

在 bin/app 下放入 first.xml：

```xml
<zui-window title="第一个窗口">
  <zui-vlayout padding="16" spacing="8">
    <zui-label height="24">Hello, ZionJS</zui-label>
    <zui-input placeholder="输入文字" height="28" />
  </zui-vlayout>
</zui-window>
```

以下代码可作为独立的 Windows 控制台 C 程序，编译输出到 bin。它不需要 LuaJIT 头文件。

```c
#include "zionjs.h"
#include <stdio.h>
int main(void) {
    ZionOptions opt = {0};
    opt.size = sizeof opt;
    opt.entry = "app/first.xml";
    ZionWindow *w = ZionCreate(&opt);
    if (!w) { fprintf(stderr, "%s\n", ZionLastError()); return 1; }
    int rc = ZionRun(w);
    if (rc) fprintf(stderr, "%s\n", ZionLastError());
    ZionDestroy(w);
    return rc != 0;
}
```

在 VS x64 开发者命令行执行
```bat
cl /nologo /utf-8 /Iinclude first.c lib\zionjs.lib /Fe:bin\first.exe
```

## 导出约定

公共接口均为 C 链接、__cdecl。字符串为 UTF-8，窗口为不透明指针。所有调用及销毁都在创建窗口的 STA 线程完成。首版一次只支持一个活动窗口，建议一个进程完成一次创建、运行、销毁。宿主持有 DLL 至窗口销毁。不要在回调中嵌套消息循环。

| 函数 | 行为 |
| --- | --- |
| ZionVersion | 高 16 位主版本，低 16 位次版本 |
| ZionCreate | 读取配置、生成 HTML、创建 WKE 窗口。失败返回 NULL。尺寸单位为逻辑像素，默认 840×560，最小 400×300 |
| ZionGetHWND | 借用原生窗口句柄，不要从外部销毁 |
| ZionRun | 驱动消息循环。初始化和排版结束后显示。正常关闭返回 0，错误返回 -1 |
| ZionPost | 复制事件名和 JSON，推入队列，页面就绪后执行。成功返回 1。返回值只说明已入队 |
| ZionClose | 异步请求关闭窗口，成功返回 1 |
| ZionDestroy | 在运行结束后释放视图、窗口和 COM 引用。成功返回 1。不得继续使用旧指针 |
| ZionCacheState | hit / written / memory |
| ZionLastError | 最近一次错误文本，线程局部借用，须及时复制 |

## 页面与宿主

给 zui-window 加 scripts="first.js"，多个脚本用空格分隔。自定义 CSS 用 stylesheet="first.css"。应用脚本和样式相对 XML 文件，框架资源使用保留的 zion/ 前缀。使用简单本地文件名，不要使用远程地址或上级路径。

```js
Zion.ready(function () {
    var info = Zion.call("host.info", {});
    Zion.on("progress", function (data) {
        document.getElementById("status").textContent = data.message;
    });
});
```

Zion.call 会同步调用 opt.on_message(window, method, args_json, user)，将其返回的 JSON 解析为 JS 值。参数只在回调期间有效。返回值由宿主持有，至少保留至下一次回调，不能返回栈指针。未知方法可返回 NULL，框架返回错误对象。避免阻塞 UI 线程。示例中的 host.info 由 tests/main.c 提供。如果自己的页面使用上面的 progress 监听，需声明 id="status" 的控件。

原生端调用 ZionPost(w, "progress", "{\"message\":\"OK\"}")。Zion.theme(true) 切换经典主题，false 切回普通主题。修改内容后可调用 ZuiLayout.refresh()。编辑器剪贴板、系统按钮和主题命令由框架处理。更多用法见三个示例的 XML 和脚本。

## 模板与布局

- zui-window 自带标题栏。zui-panel 是容器，布局由 zui-hlayout、zui-vlayout、zui-autolayout 分别负责。横排读取子项 width，竖排读取 height，默认填满，auto 按内容，裸数字为像素，比例写成 32%。
- AutoLayout 用 layout 属性或 script language="vfl" 定义约束，子项按直属 name 关联。间距写在 VFL 中。缺少求解器或约束错误会直接报错。
- ZUT 在 template 的 CDATA 中写 HTML。{{expr}} 转义输出，{% ... %} 执行 Lua 控制流，{{children()}} 展开子节点，{{include zui-attributes}} 转发公共属性。
- 整个属性值为 ${expr} 时，Lua 结果为 false 或 nil 则省略属性；if="#{expr}" 为假时省略整个元素及子树。0 和空字符串保留。只支持受信任的本地模板；HTML 转义不等同于 JS 或 CSS 转义。
- 宿主可以自行 luaL_newstate，使用独立 Lua 状态。不要把宿主的任意 Lua 求值能力暴露到 JS。示例只在宿主中执行固定算式。
