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
    global.__zionEvent = function (key, json) {
        var handler = listeners["$" + key];
        if (handler) handler(JSON.parse(json));
    };
    function theme(classic) {
        document.body.className = classic ? "classic" : "";
        call(classic ? "window.classic" : "window.default");
        if (ready) ZuiLayout.refresh();
    }
    global.Zion = {ready:global.onAllReady, call:call, on:global.defineJsCall, theme:theme};
    function report(error) {
        global.__zionError = String(error);
        call("zion.error",{message:global.__zionError});
    }
    global.onerror = function (message,source,line) { report(message+" (line "+line+")"); };
    theme(!!global.__zionClassic);
    document.addEventListener("DOMContentLoaded",function () {
        try {

            ready = true;
            pending.forEach(function (fn) { fn(); });
            pending = [];
            ZuiTemplate.translateTree(document, ZI18N.t);
            ZuiTemplate.syncWindow();
            ZuiLayout.refresh();
            global.__zionReady = !global.__zionError;
        } catch (e) { report(e); }
    },false);
}(window));
