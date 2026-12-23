ZUI.install(function () {
    "use strict";
    // Geometry and visibility requests run on the host message queue.
    window.resize = function (width,height) { return ZionJS.call("window.resize",{width:width,height:height}); };
    window.move = function (x,y) { return ZionJS.call("window.move",{x:x,y:y}); };
    window.show = function (state) { return ZionJS.call("window.show",{state:state===undefined ? "normal" : state}); };
    window.hide = function () { return ZionJS.call("window.hide"); };
    window.ontop = function (enabled) {
        return typeof enabled === "boolean" && ZionJS.call("window.ontop",{enabled:enabled ? 1 : 0});
    };
    window.icon = function (icon) {
        if (!arguments.length) return $(".zui-titlebar .zui-brand").attr("src") || "";
        if (typeof icon !== "string" || ZionJS.call("window.icon",{icon:icon}) !== true) return false;
        var image = $(".zui-titlebar .zui-brand");
        if (icon) image.attr("src",icon).removeAttr("hidden");
        else image.removeAttr("src").attr("hidden","");
        return true;
    };
    // Each ZUI document owns one window. Its controls also work without an app view.
    var $titlebar = $("#titlebar");
    var language = "en_US";
    var $maximize = $titlebar.find("#maximize");
    window.sync = syncWindow;
    function syncWindow(locale) {
        if (locale) language = locale;
        if (!$titlebar.length) return;
        var state = ZionJS.call("getWindowState",{}), zh = /^zh(?:[-_]|$)/i.test(language);
        if (state.maximized) $("html").attr("maximized", "");
        else $("html").removeAttr("maximized");
        $maximize.toggleClass("restore",state.maximized).attr("title",state.maximized ?
            ZT("window.restore",zh ? "还原" : "Restore") : ZT("window.maximize",zh ? "最大化" : "Maximize"));
        $titlebar.find("#minimize").attr("title",ZT("window.minimize",zh ? "最小化" : "Minimize"));
        $titlebar.find("#close").attr("title",ZT("window.close",zh ? "关闭" : "Close"));
    }
    $titlebar.on("click","#minimize,#maximize,#close",function () {
        ZUI.emit("titlecommand",this.id);
        ZionJS.call("window." + (this.id==="maximize" ? "toggleMaximize" : this.id));
    });
    // WKE can report document.hasFocus() as true during window blur.
    $(window).on("focus blur",function (event) {
        if (event.target !== window) return;
        if (event.type === "blur") $("html").attr("inactive", "");
        else $("html").removeAttr("inactive");
    });
    $(window).on("resize",function () {
        syncWindow();
        ZUI.layout();
        ZUI.emit("dismiss");
    });
    $(document).on("zion-language",function (e,lang) { syncWindow(lang); });
    ZUI.on("layout",function(root) {
        var title = root.querySelector(".zui-titlebar, .zui-dragstrip"), controls = root.querySelector(".zui-controls");
        ZionJS.call("window.frame",[title ? Math.round(title.getBoundingClientRect().bottom) : 0,
            controls ? Math.round(controls.getBoundingClientRect().left) : window.innerWidth,
            parseInt(getComputedStyle(document.body, null).borderTopLeftRadius,10) || 0]);
    });
});
