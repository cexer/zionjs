/* 通用 i18n 能力：翻译表存储 + 静态文案应用（title/placeholder/text）。
   业务只提供翻译数据（ZI18N.init）与调用（ZI18N.t / ZI18N.apply），不再处理细节。
   语义化声明：title="key" / placeholder="key" 声明文案与占位符的本地化键；
   仅当 key 命中翻译表才改写 textContent/title/placeholder，未命中视为字面量保留，
   故套件生成的真实提示（窗口按钮符号）与字面 placeholder 不受影响。 */
(function (global) {
    "use strict";

    var strings = {};

    function t(key) {
        return (strings && strings[key]) ? strings[key] : key;
    }

    function has(key) {
        return !!(key && strings && Object.prototype.hasOwnProperty.call(strings, key));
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

    global.ZI18N = { init: init, t: t, has: has, apply: apply };
    global.T = t;
})(window);
