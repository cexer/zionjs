/* 通用 i18n 能力：翻译表存储 + 静态文案应用（title/placeholder/text）。
   ZI18N.text 仅读页面缓存。宿主词表由 install 更新，init 可单独提供脚本缺省值。
   语义化声明：title="key" / placeholder="key" 声明文案与占位符的本地化键；
   仅当 key 命中翻译表才改写 textContent/title/placeholder，未命中视为字面量保留，
   故套件生成的真实提示（窗口按钮符号）与字面 placeholder 不受影响。 */
(function (global) {
    "use strict";

    // The host owns the active dictionary. init() supplies optional JS defaults.
    var strings = {}, nativeStrings = {}, own = Object.prototype.hasOwnProperty;
    var en = {"button.ok":"OK", "button.cancel":"Cancel"};
    var zh = {"button.ok":"确定", "button.cancel":"取消"};
    var defaults = en;

    function t(key, fallback) {
        if (own.call(nativeStrings,key)) return nativeStrings[key];
        if (own.call(strings,key)) return strings[key];
        if (own.call(defaults,key)) return defaults[key];
        return fallback == null ? key : fallback;
    }

    function has(key) {
        return own.call(nativeStrings,key) || own.call(strings,key) || own.call(defaults,key);
    }

    function install(next, lang) {
        nativeStrings = next || {};
        defaults = /^zh(?:[-_]|$)/i.test(lang || "") ? zh : en;
    }

    function init(next) {
        strings = next || {};
    }

    /* 原始声明键保存在元素上（__ziKey/__ziPh），换表再次 apply 时仍按原键
       翻译，避免语义化 title/placeholder 接口在覆盖后丢失原键。 */
    function apply() {
        var els = document.querySelectorAll("[title]");
        for (var i = 0; i < els.length; i++) {
            var el = els[i];
            var key = el.__ziKey || el.getAttribute("title");
            el.__ziKey = key;
            var value = t(key);
            if (value !== key) {
                if (el.childElementCount === 0) el.textContent = value;
                el.setAttribute("title", value);
            }
        }
        var placeholders = document.querySelectorAll("[placeholder]");
        for (var j = 0; j < placeholders.length; j++) {
            var el2 = placeholders[j];
            var pk = el2.__ziPh || el2.getAttribute("placeholder");
            el2.__ziPh = pk;
            var translated = t(pk);
            if (translated !== pk) el2.setAttribute("placeholder", translated);
        }
    }

    var api = global.ZionJS || (global.ZionJS = {});
    global.ZI18N = api.i18n = {init:init, text:t, has:has, apply:apply};
    api._install = install;
    global.ZT = t;
})(window);
