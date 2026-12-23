ZionJS.ready(function () {
    var info = ZionJS.call("host.info");
    console.info("Page ready:", document.title);
    ZionJS.log("info", "Demo ready: " + document.title, "demo.js");
    if (info.theme) ZUI.theme(info.theme);
    var themes = ["win98", "winxp", "modern"];
    $("#theme").on("click",function () {
        var current = themes.indexOf(ZUI.theme());
        ZUI.theme(themes[(current + 1) % themes.length]);
    });
    $("#status").text("ZionJS     /     WKE + LuaJIT     /     HTML cache: " + info.cache);
    // Let the current mount and layout finish before measuring controls.
    ZionJS.on("verify", function () {
        setTimeout(function () {
            var theme = $("#theme")[0];
            var before = ZUI.theme(), seen = {};
            for (var i = 0; i < themes.length; ++i) {
                theme.click();
                seen[ZUI.theme()] = true;
            }
            var switched = themes.every(function (name) { return seen[name]; });
            var ok = info.answer === 42 && info.pid > 0 && window.innerWidth > 0 && theme.offsetWidth > 0 &&
                switched && before === ZUI.theme() && window.verifyDemo();
            ZionJS.call("demo.checked", {ok:!!ok});
        }, 0);
    });
});
