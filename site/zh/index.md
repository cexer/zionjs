**一个 ZionJS 应用由清晰的分层组成。** C 宿主拥有窗口、消息循环和业务数据；XML 声明控件；ZUT 把可复用模板编译为 HTML；页面运行时（`ZUI`、`ZI18N`、jQuery）挂载组件并与宿主交换 JSON；CSS 主题用一份共享描述统一外观。

## 框架由哪些层组成

| 层 | 你编写什么 | ZionJS 提供什么 | 详细说明 |
| --- | --- | --- | --- |
| 宿主 | C/C++ 入口、回调和状态 | 窗口生命周期、单一 STA 消息循环、ABI 句柄、JSON 桥 | [C 宿主集成](bridge.html) · [C 接口参考](api.html) |
| 视图 | 含控件与数据绑定的 `app.xml` | 解析器、组件解析、生成 HTML 缓存 | [模板编写](templates.html) · [动态属性与绑定](bindings.html) |
| 组件 | `.zut` 模板与组件脚本 | 编译器、挂载、实例 API、事件 | [组件与业务接入](components.html) · [组件参考](window.html) |
| 页面运行时 | `ZionJS.ready` 回调与界面逻辑 | `ZionJS`、`ZUI`、`ZI18N`、jQuery 与插件 | [JavaScript 与组件 API](javascript.html) |
| 外观 | 组件样式与主题文件 | 级联、按组件的主题覆盖、运行时切换 | [主题与适配](themes.html) |
| 分发 | 构建与打包脚本 | LuaJIT 缓存、SDK 目录布局、诊断 | [构建、测试与发布](release.html) |

先读[概念与架构](concepts.html)了解完整生命周期和所有权规则。下面的示例按框架本身的顺序展开：XML → 模板 → 实例 → 页面行为 → 宿主。

## 从最简单的视图开始

一个文件生成一个窗口。保存为 `app/app.xml` 并让宿主加载即可，此时不需要写任何 JavaScript。

```xml
<window title="Export" buttons="close">
  <vlayout padding="12" spacing="8">
    <div>Enter a <strong>project name</strong> and select a format.</div>
    <editbox id="name" height="28"/>
    <dropbox height="28"><item value="png">PNG</item></dropbox>
    <pushbutton height="30">Save</pushbutton>
  </vlayout>
</window>
```

同一份画廊 XML 在三种内置主题下都能渲染。切换下方预览即可对比；CSS 级联和自定义主题见[主题与适配](themes.html)。

<!-- GALLERY_PREVIEW -->

## 加入行为：从组件到宿主数据

### 1. 定义组件模板

`.zut` 文件放模板（HTML 结构），需要交互时再放组件脚本。保存为 `app/components/counter/counter.zut`。`@{root}` 标记交互根元素，`@{attributes}` 转发通用属性，`children()` 插入调用方传入的文字。

```xml
<?xml version="1.0" encoding="UTF-8"?>
<zui>
  <template name="counter">
    <button type="button" @{root} @{attributes}>
      {{ children() }}
    </button>
  </template>

  <script for="counter">
    ZUI.install(function () {
      ZUI.component("counter", {
        mount: function (dom) {
          $(dom).on("click.counter", function () {
            ZUI.notify(dom, "increment", 1);
          });
          return {
            enable: function (yes) { $(dom).prop("disabled", !yes); }
          };
        },
        unmount: function (dom) {
          $(dom).off(".counter");
        }
      });
    });
  </script>
</zui>
```

### 2. 声明组件实例

XML 用标签名选择组件，用属性传入参数。每个实例拥有自己的状态和公开接口。

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

### 3. 绑定页面脚本

`ZionJS.ready` 在语言表和运行时准备好之后执行。页面监听组件事件，同步调用宿主，随后接收宿主排队的回传事件。这是完整的业务闭环；共享状态、生命周期和错误规则见[组件与业务接入](components.html)。

```js
ZionJS.ready(function () {
    var button = $counter("#add");
    button.dom.on("increment", function () {
        button.enable(false);
        if (!ZionJS.call("increment", {})) {
            button.enable(true);
            ZionJS.log("error", "Post failed");
        }
    });
    ZionJS.on("count", function (value) {
        $("#total").text(value);
        $("#add").counter.enable(true);
    });
});
```

### 4. 从 C 宿主打开窗口

宿主接收 `increment`，同步返回结果，再把新计数投递给页面。`zionjsRunWindow` 显示窗口并处理消息，直到窗口关闭。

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

## 按目标选择阅读路径

- **先理解整体架构：**[概念与架构](concepts.html) 讲清运行时生命周期、数据流、线程、所有权与信任边界，再回到本页跑示例。
- **编写模板和界面：**[模板编写](templates.html) 从第一个模板讲到 Lua、片段复用与标签覆盖；[动态属性与绑定](bindings.html) 讲 `eval:`、`attr:` 与 `call:` 条件。
- **定义可复用控件并在业务中使用：**[组件与业务接入](components.html) 讲模块与实例状态、公开接口、事件、更新和清理，以及宿主调用/回传事件如何连到 C。精确签名、参数与事件查 [JavaScript 与组件 API](javascript.html) 和[组件参考](window.html)。
- **适配外观与语言：**[主题与适配](themes.html) 讲样式级联、组件资源声明、自定义主题和运行时切换；[多语言](locale.html) 讲译表、回退规则和实时切换。
- **接入 C 宿主或发布 SDK：**[C 宿主集成](bridge.html) 逐步搭建桥接；[C 接口参考](api.html) 列出全部导出函数、类型与所有权规则；[构建、测试与发布](release.html) 讲 zmake/VS 构建、测试、打包与运行目录。

x64 SDK 从 [GitHub Releases](https://github.com/cexer/zionjs/releases/latest) 下载；完整画廊 [gallary.xml](bin/tests/gallary.xml) 与[计数器示例](examples/counter/)在仓库中。
