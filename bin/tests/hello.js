ZionJS.ready(function () {
    var input = document.getElementById("name"), out = document.getElementById("answer");
    function greet() {
        var info = ZionJS.call("host.info");
        out.textContent = ZionJS.i18n("hello.prefix","Hello, ") + (input.value || ZI18N.t("hello.world")) + "!\n" +
            "JavaScript  →  C  →  LuaJIT  →  JavaScript\n6 × 7 = " + info.answer +
            "        /        PID  " + info.pid;
    }
    document.getElementById("greet").onclick = greet;
    document.getElementById("language").onclick = function () {
        ZionJS.call("demo.language", ZI18N.t("hello.next"));
    };
    ZionJS.on("languageChanged",greet);
    input.onkeydown = function (event) { if (event.keyCode === 13) greet(); };
    greet();
    window.verifyDemo = function () {
        input.value = "测试";
        document.getElementById("greet").click();
        return out.textContent.indexOf("测试") >= 0 && out.textContent.indexOf("= 42") >= 0;
    };
});
