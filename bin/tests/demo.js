ZionJS.ready(function () {
    var info = ZionJS.call("host.info");
    if (info.theme) ZionJS.theme(info.theme);
    document.getElementById("theme").onclick = function () {
        ZionJS.theme(document.body.className === "win98" ? "default" : "win98");
    };
    document.getElementById("status").textContent = "ZionJS     /     WKE + LuaJIT     /     HTML cache: " + info.cache;
    ZionJS.on("verify", function () {
        var root = document.querySelector(".zui-window"), theme = document.getElementById("theme");
        var before = document.body.className;
        theme.click();
        var switched = before !== document.body.className;
        theme.click();
        var ok = info.answer === 42 && info.pid > 0 && root.offsetWidth > 0 && theme.offsetWidth > 0 &&
            switched && before === document.body.className && window.verifyDemo();
        ZionJS.call("demo.checked", {ok:!!ok});
    });
});
