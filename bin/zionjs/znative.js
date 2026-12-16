// ES5. Native events are queued until this document has finished initial layout.
(function (global) {
    "use strict";
    var pending = [], listeners = {}, ready = false;
    function call(name, args) {
        if (name === "windowCommand") name = "window." + args.command;
        return JSON.parse(global.wkeCallNative(name, JSON.stringify(args || {})));
    }
    global.callNative = call;
    global.onAllReady = function (fn) {
        if (ready) fn(); else pending.push(fn);
    };
    global.defineJsCall = function (name, fn) {
        listeners["$" + name] = fn;
    };
    global.__zionjsEvent = function (key, json) {
        var handler = listeners["$" + key];
        if (handler) handler(JSON.parse(json));
    };
    function theme(name) {
        name = String(name).replace(/\.css$/, "");
        if (!/^[a-zA-Z0-9_-]+$/.test(name)) throw Error("Invalid theme name");
        var css = global.wkeCallNative("window.readTheme",name);
        if (!css || css.indexOf('{"ok":false')===0) throw Error("Cannot load theme "+name);
        document.getElementById("zionjs-theme").textContent = css;
        document.body.className = name;
        if (ready) ZuiLayout.refresh();
    }
    global.ZionJS = {ready:global.onAllReady, call:call, on:global.defineJsCall, theme:theme};
    function report(error) {
        global.__zionjsError = String(error);
        call("zionjs.error",{message:global.__zionjsError});
    }
    global.onerror = function (message,source,line) { report(message+" (line "+line+")"); };
    document.addEventListener("DOMContentLoaded",function () {
        try {

            ready = true;
            pending.forEach(function (fn) { fn(); });
            pending = [];
            ZuiTemplate.translateTree(document, ZI18N.t);
            ZuiTemplate.syncWindow();
            ZuiLayout.refresh();
            global.__zionjsReady = !global.__zionjsError;
        } catch (e) { report(e); }
    },false);
}(window));
