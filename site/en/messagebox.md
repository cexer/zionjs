## Show the built-in dialog

Every window supplies a message box. This example needs no additional XML. Button captions can change with the language. Clicking OK always returns the command `accept`.

```js
ZionJS.ready(function () {
    ZUI.messageBox("Save changes?", function (command) {
        if (command === "accept") {
            ZionJS.log("Save confirmed");
        } else if (command === "cancel") {
            ZionJS.log("Cancelled");
        } else {
            ZionJS.log("Closed by the application");
        }
    });
});
```

## Ask a follow-up question

Calling without arguments returns a controller without opening the dialog. Each prompt closes before its callback runs, so the callback can safely start the next step. Both forms also accept `{text, callback}`. Each window displays one prompt at a time.

```js
ZionJS.ready(function () {
    var box = ZUI.messageBox();
    box.show("Start export?", function (command) {
        if (command !== "accept") return;
        box.show("Open the output folder?", function (next) {
            ZionJS.log(next);
        });
    });
});
```

## Customize the buttons

The XML below places two buttons under the built-in message area. The `label` supplies the caption. The `command` determines the string sent to the callback. A button with `command="save"` returns `"save"` without calling the host. Use `$("#ask").messageBox()` to get the custom controller, or pass arguments to open it directly as shown below.
