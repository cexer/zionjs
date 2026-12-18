ZionJS.ready(function () {
    var info = ZionJS.call("host.info");
    console.info("Page ready:", document.title);
    ZionJS.log("info", "Demo ready: " + document.title, "demo.js");
    if (info.theme) ZUI.theme(info.theme);
    var themes = ["win98", "winxp", "default"];
    $("#theme").on("click",function () {
        var current = themes.indexOf(document.body.className);
        ZUI.theme(themes[(current + 1) % themes.length]);
    });
    $("#status").text( "ZionJS     /     WKE + LuaJIT     /     HTML cache: " + info.cache);
    ZionJS.on("verify", function () {
        var root = $(".zui-window")[0], theme = $("#theme")[0];
        var before = document.body.className, seen = {};
        for (var i = 0; i < themes.length; ++i) {
            theme.click();
            seen[document.body.className] = true;
        }
        var switched = themes.every(function (name) { return seen[name]; });
        var ok = info.answer === 42 && info.pid > 0 && root.offsetWidth > 0 && theme.offsetWidth > 0 &&
            switched && before === document.body.className && window.verifyDemo();
        ZionJS.call("demo.checked", {ok:!!ok});
    });
});
