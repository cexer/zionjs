ZionJS.ready(function () {
    var input = $("#name"), out = $("#answer");
    function greet() {
        var info = ZionJS.call("host.info");
        out.text(ZI18N.get("hello.prefix","Hello, ") + (input.val() || ZT("hello.world")) + "!\n" +
            "JavaScript  →  C  →  LuaJIT  →  JavaScript\n6 × 7 = " + info.answer +
            "        /        PID  " + info.pid);
    }
    $("#greet").on("click",greet);
    $("#language").on("click",function () {
        ZionJS.call("demo.language", ZT("hello.next"));
    });
    ZionJS.on("languageChanged",greet);
    input.on("keydown",function (event) { if (event.keyCode === 13) greet(); });
    greet();
    window.verifyDemo = function () {
        input.val("测试");
        $("#greet").trigger("click");
        return out.text().indexOf("测试") >= 0 && out.text().indexOf("= 42") >= 0;
    };
});
