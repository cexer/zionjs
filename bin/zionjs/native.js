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
    var levels = {DEBUG:0, INFO:1, WARNING:2, ERROR:3};
    function log(level, message, source, line) {
        if (arguments.length === 1) {
            message = level;
            level = levels.INFO;
        }
        if (typeof level === "string") level = levels[level.toUpperCase()];
        if (line == null) line = 0;
        if (typeof level !== "number" || level < 0 || level > 3 || level !== (level|0) ||
            typeof line !== "number" || line < 0 || line !== (line|0)) return false;
        return call("zionjs.log", {level:level, message:String(message), source:source || "web", line:line}) === true;
    }
    // This WKE ABI does not expose a native console observer. Preserve the
    // original JS methods and forward the same call through the trusted bridge.
    function printable(value) {
        try {
            if (value && typeof value === "object") {
                try { return JSON.stringify(value); } catch (ignored) {}
            }
            return String(value);
        } catch (ignored) { return "[unprintable]"; }
    }
    var consoleObject = global.console || (global.console = {});
    function observe(method, level) {
        var original = consoleObject[method];
        consoleObject[method] = function () {
            if (original) {
                try { original.apply(consoleObject,arguments); } catch (ignored) {}
            }
            if (method === "assert" && arguments[0]) return;
            var fields = [];
            for (var i = method === "assert" ? 1 : 0; i < arguments.length; i++)
                fields.push(printable(arguments[i]));
            call("zionjs.console", {level:level, source:"console." + method,
                message:fields.join(" ") || (method === "assert" ? "Assertion failed" : "")});
        };
    }
    observe("debug",levels.DEBUG);
    observe("log",levels.INFO);
    observe("info",levels.INFO);
    observe("warn",levels.WARNING);
    observe("error",levels.ERROR);
    observe("assert",levels.ERROR);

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
    global.ZionJS = {log:log, i18n:i18n, translateTable:translateTable, ready:global.onAllReady, call:call, on:global.defineJsCall, theme:theme};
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
