Zion.ready(function () {
    ZI18N.init({"edit.cut":"剪切","edit.copy":"复制","edit.paste":"粘贴","edit.select-all":"全选"});
    var info = Zion.call("host.info");
    if (info.theme) Zion.theme(info.theme);
    document.getElementById("theme").onclick = function () {
        Zion.theme(document.body.className === "classic" ? "default" : "classic");
    };
    document.getElementById("status").textContent = "ZionJS     /     WKE + LuaJIT     /     HTML cache: " + info.cache;
    Zion.on("verify", function () {
        var root = document.querySelector(".zui-window"), theme = document.getElementById("theme");
        var before = document.body.className;
        theme.click();
        var switched = before !== document.body.className;
        theme.click();
        var ok = info.answer === 42 && info.pid > 0 && root.offsetWidth > 0 && theme.offsetWidth > 0 &&
            switched && before === document.body.className && window.verifyDemo();
        Zion.call("demo.checked", {ok:!!ok});
    });
});
