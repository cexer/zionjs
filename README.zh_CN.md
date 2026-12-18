# ZionJS

[English](README.md) · [中文文档](https://cexer.github.io/zionjs/zh/) · [计数器示例](examples/counter/)

ZionJS 用一个 C 接口的动态库，把 XML 声明、组件模板和 JavaScript 变成 Windows x64 桌面窗口。宿主保留业务数据、消息循环和窗口生命周期的控制权，界面通过 JSON 与宿主通信。

[下载 x64 SDK](https://github.com/cexer/zionjs/releases/latest) · [JavaScript API](https://cexer.github.io/zionjs/zh/javascript.html) · [模板语法](https://cexer.github.io/zionjs/zh/templates.html) · [C 接口与事件](https://cexer.github.io/zionjs/zh/bridge.html) · [C 函数参考](https://cexer.github.io/zionjs/zh/api.html) · [多语言](https://cexer.github.io/zionjs/zh/locale.html) · [主题](https://cexer.github.io/zionjs/zh/themes.html)

同一份 [gallary.xml](bin/tests/gallary.xml) 支持 **Win98**、**Windows XP（Luna 蓝色）** 和 **现代主题**。默认打开 Win98，点一次「切换界面风格」即可预览 XP。在 `window` 上写 `theme="winxp"` 或在运行时调用 `ZUI.theme("winxp")`。现代主题用 `theme="modern"`。

[主题与组件样式](https://cexer.github.io/zionjs/zh/themes.html) 分开管理。页面配色和字体放在 `themes/modern.css` 等公共主题文件。组件把基础样式及主题覆盖放在自己的目录里，通过 ZUT 的 `<style for="gridbox" theme="modern" src="gridbox.modern.css"/>` 显式加载。

左侧每个组件一个页签，中间可直接操作。右侧事件框跨页保留最近 200 条记录，支持复制和清空。运行 `bin\tests.exe overview.xml` 可打开组件参考页使用的紧凑示例。

[![ZionJS · Win98](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/win98-gallery.png)

| Windows XP · Luna | 现代主题 |
| --- | --- |
| [![ZionJS · Windows XP](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/winxp-gallery.png) | [![ZionJS · 现代主题](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png)](https://cexer.github.io/zionjs/gallery/zh_CN/modern-gallery.png) |

```bat
bin\tests.exe gallary.xml --lang=zh_CN
bin\tests.exe gallary.xml --lang=zh_CN --alternate
```

## 为什么这样设计

- **单进程。** [WKE](https://github.com/cexer/wke) 将 WKE / WebKit 嵌入宿主，打开设置窗口无需另起浏览器进程。
- **快速启动。** [pugixml](https://pugixml.org/) 读取 XML，[LuaJIT](https://luajit.org/) 编译 ZUT 模板，生成的 HTML 缓存在 XML 旁边。再次启动命中缓存即可跳过模板展开。[cJSON](https://github.com/DaveGamble/cJSON) 处理桥接数据。
- **模板复用。** 同一份组件可以在多个窗口声明。普通表单使用横排和竖排，需要跨控件约束时用 [AutoLayout](https://github.com/lume/autolayout) 与 Kiwi，只有使用 VFL 的页面才加载求解器。

只加载可信的本地资源，脚本使用 ES5。老版 WebKit 与宿主共用进程，无法隔离不可信网页，渲染器崩溃也会影响宿主。

## 三步运行

1. 克隆仓库，运行 `bin\tests.exe` 默认打开画廊的「全部控件」。运行 `bin\tests.exe hello.xml` 看问候示例，或运行 `bin\tests.exe controls.xml` 查看带行操作的表格。仓库含 Release 文件，无需构建前端。
2. 在仓库根目录打开 **VS 2022 x64 本机工具命令提示符**，执行 `examples\counter\build.cmd`，再运行 `build\counter\counter.exe`。点击 **+1**，原生计数值会更新。
3. 自己接入时包含 [zionjs.h](include/zionjs.h)，链接 `lib/zionjs.lib`，将 bin 的六个 DLL 和完整的 `zionjs/` 目录放到 EXE 旁边，业务 XML 和 JS 放到同级的 `app/`。入口路径相对 DLL 解析。

完整项目见 [ZTrayIt](https://github.com/cexer/ztrayit)。从[宿主适配器](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)到[窗口声明](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml)，可以看到托盘程序如何保留自己的消息循环并在关闭窗口时隐藏界面。

**拖放预览。** 把可信的本地 XML 文件拖到任意 tests.exe 窗口。根节点为 `<window>` 的文档会在独立窗口打开，脚本、样式和图标相对 XML 所在目录解析。预览只在内存生成，不改写同名 HTML。错误记录在 bin/log 下。脚本可以调用原生桥，只打开可信文件。

## XML 与 ZUT

业务 XML 以 `window` 为根，原生 HTML 和框架组件可以混写。`button` 是原生按钮，`pushbutton` 是 ZionJS 按钮。

[窗口](https://cexer.github.io/zionjs/zh/window.html)的内容区是无边框面板。多个控件要纵向排列时，像下面这样用 `vlayout` 包起来。横排用 `hlayout`。要给一组控件加上与标签页相同的边框，可在布局外包一层 `<panel border="true">`。

```xml
<window title="导出" buttons="close">
  <vlayout padding="12" spacing="8">
    <div>输入<strong>项目名</strong>并选择格式。</div>
    <editbox id="name" height="28"/>
    <dropbox height="28"><item value="png">PNG</item></dropbox>
    <pushbutton height="30">保存</pushbutton>
  </vlayout>
</window>
```

在 `.zut` 中，`#{expr}` 转义输出，`?{expr}` 令属性可选，`if="?{expr}"` 控制整个元素，`@{name}` 引用模板。`{{ code }}` 与 `{% code %}` 等价，都执行 Lua 语句，不自动输出返回值。

## 一次点击如何走完整个流程

**定义组件**。在可执行文件旁创建 `app/components/counter.zut`。窗口 XML 传入按钮文字和尺寸，Lua 按模板生成 HTML。`@{root}` 指定挂载行为的按钮，`@{attributes}` 转发 ID 和高度。组件把点击转换成 `increment` 事件，业务决定如何处理它。

在 `.zut` 中，`<zui>` 直属的 `<template>` 与 `<script>` 正文按原文读取，直接写 HTML、Lua 和 JS，无需 CDATA。外层属性、默认实例与 `app.xml` 仍遵循 XML 规则。见 [ZUT 正文规则](https://cexer.github.io/zionjs/zh/templates.html)。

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

在 `app/app.xml` **声明实例**。窗口生成整份 HTML 和标题栏，标签占用剩余高度。

```xml
<window buttons="min|max|close" title="Counter" size="480x320">
  <script src="app.js"/>
  <vlayout padding="16" spacing="10">
    <counter id="add" height="32">+1</counter>
    <static id="total">0</static>
  </vlayout>
</window>
```

在 `app/app.js` **绑定事件**。调用同步返回 JSON 布尔值，计数值由另一条排队事件送达。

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

`ZUI.install` 立即执行模块函数，参数就是本页的 `ZUI`。`ZUI.component` 登记行为，`mount` 为每个实例返回独立的公开接口。`$counter("#add")` 和 `$("#add").counter` 取到同一个对象。`button.dom` 是根节点的 jQuery 对象，可用来监听事件。上例在等待宿主回传新计数时禁用按钮。

注册后，组件类型共享的函数和状态放在 `ZUI.组件名` 下。例如 `ZUI.gridbox.cancelDrag()` 取消本页正在进行的列宽拖动，`$gridbox("#files").widths()` 只读取指定表格的列宽。

阅读[定义组件与运行时](https://cexer.github.io/zionjs/zh/components.html)，用两个实例练习共享模块、更新与清理。查阅 [JavaScript 接口](https://cexer.github.io/zionjs/zh/javascript.html) 了解框架和组件各自的方法。

用 C **加载窗口**。回调收到原样传入的指针。投递事件时框架复制 JSON 字节，局部缓冲区可以安全离开作用域。窗口关闭后循环结束。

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

## 多语言与部署

用 `zionjsLoadTranslateTable` 加载多份[语言表](bin/tests/zh_CN.xml)，再用 `zionjsSetTranslateLanuage`（现有 ABI 拼写）选择语言。`zionjsGetOSLanguage()` 返回 Windows 显示语言。示例在中文系统选 zh_CN，其余选 en_US。XML 写 `label="hello.greet"`。实时查宿主用 `ZI18N.get(key, fallback)`，读 JS 缓存用 `ZI18N.text(key)`，动态文案可监听 `ZionJS.on("languageChanged", fn)`。

直接打开 [zionjs-vs2022.sln](zionjs-vs2022.sln)，选择 `dll-release | x64` 即可编译。需要重新生成工程时，安装 VS 2022 并把 zmake 加入 PATH，执行 `build.bat r` 构建，`python -B tests/smoke.py` 验证，`python -B tools/package.py` 打带版本号的 SDK。失败时读 `zionjsGetLastError()`。示例日志追加到 `bin/log/tests-YYYY-MM-DD.log`。

自有代码使用 [0BSD](LICENSE)。[第三方许可](licenses/)包含 [WKE](licenses/wke/NOTICE.txt)。分发应用前请核对 LGPL 对应源码及再分发要求和微软运行库条款。

[WKE 文件头](licenses/wke/wke.LICENSE.txt) 声明 LGPL，未指定版本。[SwinX](https://gitee.com/setoutsoft/swinx/blob/3b4d72c3358f253e90bac79339b4889a928e4d23/license_CN.txt) 非商用免费，商用需联系作者付费。当前 Windows 构建未启用 SwinX。

## 动态属性

右键菜单可以按记录动态显示操作。`visible="eval:data.hasProfile"` 读取当前行，`attr:invoke` 读取当前 DOM 的属性，`call:canOpen` 调用标签的内嵌函数或窗口全局函数。只执行可信模板中的代码。参见[菜单项和作用域](https://cexer.github.io/zionjs/zh/menuitem.html)。

## 组件索引

**窗口**

[window](https://cexer.github.io/zionjs/zh/window.html) · [panel](https://cexer.github.io/zionjs/zh/panel.html) · [groupbox](https://cexer.github.io/zionjs/zh/groupbox.html) · [statusbar](https://cexer.github.io/zionjs/zh/statusbar.html)

**排版**

[hlayout](https://cexer.github.io/zionjs/zh/hlayout.html) · [vlayout](https://cexer.github.io/zionjs/zh/vlayout.html) · [tilelayout](https://cexer.github.io/zionjs/zh/tilelayout.html) · [autolayout](https://cexer.github.io/zionjs/zh/autolayout.html) · [hsplitter](https://cexer.github.io/zionjs/zh/hsplitter.html) · [vsplitter](https://cexer.github.io/zionjs/zh/vsplitter.html)

**表单**

[static](https://cexer.github.io/zionjs/zh/label.html) · [pushbutton](https://cexer.github.io/zionjs/zh/button.html) · [editbox](https://cexer.github.io/zionjs/zh/input.html) · [checkbox](https://cexer.github.io/zionjs/zh/check.html) · [dropbox](https://cexer.github.io/zionjs/zh/select.html) · [dropbox / item](https://cexer.github.io/zionjs/zh/option.html) · [slider](https://cexer.github.io/zionjs/zh/slider.html) · [imagebox](https://cexer.github.io/zionjs/zh/image.html) · [editbox（多行）](https://cexer.github.io/zionjs/zh/textbox.html)

**数据**

[gridbox](https://cexer.github.io/zionjs/zh/grid.html) · [column](https://cexer.github.io/zionjs/zh/column.html) · [row](https://cexer.github.io/zionjs/zh/row.html) · [cell](https://cexer.github.io/zionjs/zh/cell.html) · [listbox](https://cexer.github.io/zionjs/zh/listbox.html) · [listbox / item](https://cexer.github.io/zionjs/zh/listitem.html)

**导航**

[tabstrip](https://cexer.github.io/zionjs/zh/tabstrip.html) · [tablayout](https://cexer.github.io/zionjs/zh/tablayout.html) · [tab](https://cexer.github.io/zionjs/zh/tab.html)

**对话框与菜单**

[messagebox](https://cexer.github.io/zionjs/zh/confirm.html) · [menubox](https://cexer.github.io/zionjs/zh/menu.html) · [menubox / item](https://cexer.github.io/zionjs/zh/menuitem.html) · [separator](https://cexer.github.io/zionjs/zh/menusep.html)

**内部模板**

[attributes](https://cexer.github.io/zionjs/zh/attributes.html) · [root](https://cexer.github.io/zionjs/zh/root.html) · [titlebar](https://cexer.github.io/zionjs/zh/titlebar.html) · [tooltip](https://cexer.github.io/zionjs/zh/tooltip.html)
