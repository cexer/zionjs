## 直接显示内置消息框

窗口自带消息框。下面的脚本不依赖任何自定义 XML。按钮上的文字面向用户，回调收到的动作名供程序判断。即使按钮显示的是“确定”，回调收到的仍是 `accept`。

```js
ZionJS.ready(function () {
    ZUI.messageBox("保存修改吗？", function (command) {
        if (command === "accept") {
            ZionJS.log("用户确认保存");
        } else if (command === "cancel") {
            ZionJS.log("用户取消");
        } else {
            ZionJS.log("对话框已被程序关闭");
        }
    });
});
```

## 连续询问

无参调用只取得控制器。一次显示只回调一次，关闭后再回调，因此可以在回调里询问下一步。也可以传入 `{text, callback}`。每个窗口同时只显示一个消息框。

```js
ZionJS.ready(function () {
    var box = ZUI.messageBox();
    box.show("开始导出吗？", function (command) {
        if (command !== "accept") return;
        box.show("打开输出目录吗？", function (next) {
            ZionJS.log(next);
        });
    });
});
```

## 自定义按钮

下面的 XML 在正文下方添加两个按钮。`label` 控制显示文字，`command` 决定回调收到的字符串。写成 `command="save"` 就会收到 `"save"`，按钮本身不会调用宿主。用 `$("#ask").messageBox()` 获取此实例，或像下方示例一样带参数直接打开。
