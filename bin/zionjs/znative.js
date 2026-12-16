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
    function i18n(key, fallback, lang) {
        return call("zionjs.translateString", {key:key, fallback:fallback, lang:lang});
    }
    function translateTable(lang) {
        return call("zionjs.translateTable", {lang:lang});
    }
    function installLanguage(lang) {
        ZI18N.install(lang ? translateTable(lang) : {});
    }
    global.__zionjsEvent = function (key, json) {
        if (key === "zionjs.language") {
            var language = JSON.parse(json).language;
            installLanguage(language);
            ZionJSTemplate.closeMenu();
            ZionJSTemplate.translateTree(document, ZI18N.t);
            ZionJSTemplate.syncWindow(language);
            var changed = listeners.$languageChanged;
            if (changed) changed(language);
            ZuiLayout.refresh();
            return;
        }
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
    global.ZionJS = {i18n:i18n, translateTable:translateTable, ready:global.onAllReady, call:call, on:global.defineJsCall, theme:theme};
    function report(error) {
        global.__zionjsError = String(error);
        call("zionjs.error",{message:global.__zionjsError});
    }
    global.onerror = function (message,source,line) { report(message+" (line "+line+")"); };
    document.addEventListener("DOMContentLoaded",function () {
        try {

            var pack = call("zionjs.language");
            installLanguage(pack.language);
            ready = true;
            pending.forEach(function (fn) { fn(); });
            pending = [];
            ZionJSTemplate.translateTree(document, ZI18N.t);
            ZionJSTemplate.syncWindow(pack.language);
            ZuiLayout.refresh();
            global.__zionjsReady = !global.__zionjsError;
        } catch (e) { report(e); }
    },false);
}(window));
