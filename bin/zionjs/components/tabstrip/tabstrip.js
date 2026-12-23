ZUI.install(function () {
    "use strict";
    var panels=Object.create(null), hosts=Object.create(null);
    var translateTree=ZUI.translate;
    ZUI.templates("[pages]").each(function () {
        for (var n = 0; n < this.children.length; n++) {
            var panel = this.children[n];
            if (!panel.id || panels[panel.id]) throw Error("Invalid panel id: " + panel.id);
            panels[panel.id] = panel;
            hosts[panel.id] = this.getAttribute("host");
        }
    });
    var tabs = document.querySelectorAll("[page]");
    for (var t = 0; t < tabs.length; t++) {
        var target = tabs[t].getAttribute("page");
        if (!Object.prototype.hasOwnProperty.call(panels, target)) throw Error("Unknown panel " + target);
    }
    function mountTabs(scope) {
        var strips = scope.querySelectorAll(".zui-tabstrip");
        Array.prototype.forEach.call(strips,function(strip) {
            if (strip._zuiTabs || !strip.children.length) return;
            var button = strip.querySelector("button[page]:not([hidden])");
            if (!button) return;
            var first = button.getAttribute("page"), target = hosts[first];
            var layouts = scope.querySelectorAll(".zui-tablayout");
            for (var i=0; i<layouts.length; ++i) {
                if (layouts[i].id===target) {
                    tabStrip(strip,layouts[i]).select(first);
                    return;
                }
            }
        });
    }
    // Instances belong to the host. The same definition may also be used in a nested preview.
    function prepare(name, host, translate, options) {
        var cache = host._zuiPages || (host._zuiPages = Object.create(null));
        if (cache[name]) return cache[name];
        if (!Object.prototype.hasOwnProperty.call(panels,name)) throw Error("Unknown page " + name);
        var panel = panels[name].cloneNode(true);
        $(panel).addClass("zui-tabpage");
        panel.setAttribute("hidden","");
        translateTree(panel, translate || ZT);
        ZUI.mount(panel);
        if (!options || !options.isolated) host.appendChild(panel);
        cache[name] = panel;
        if (options && options.onPrepare) {
            try { options.onPrepare(name,panel); }
            catch (e) {
                if (panel.parentNode) host.removeChild(panel);
                delete cache[name];
                throw e;
            }
        }
        ZUI.emit("activate",panel);
        return panel;
    }
    function page(name, host, translate, options) {
        var panel = prepare(name,host,translate,options), old = host._zuiCurrent;
        if (old === panel) return panel;
        ZUI.emit("pageleave",old);
        ZUI.emit("dismiss");
        if (old) {
            old._zuiScroll = [host.scrollLeft,host.scrollTop];
            old.setAttribute("hidden","");
            // Independent gallery examples may deliberately reuse control IDs.
            if (options && options.isolated) host.removeChild(old);
        }
        if (!panel.parentNode) host.appendChild(panel);
        panel.removeAttribute("hidden");
        host._zuiCurrent = panel;
        host._zuiRestore = panel._zuiScroll || [0,0];
        ZUI.notify(host,"pageselect",name);
        return panel;
    }
    function ZionJSTabStrip() {}
    function tabStrip(strip, host, translate, request, options) {
        translate = translate || ZT;
        var buttons = Array.prototype.slice.call(strip.children);
        strip.onkeydown = function (e) {
            if (e.keyCode<37 || e.keyCode>40) return;
            var step=e.keyCode<=38 ? -1 : 1, i=buttons.indexOf(e.target);
            if (i<0) return;
            e.preventDefault();
            for (i+=step; buttons[i]; i+=step) {
                if (buttons[i].hasAttribute("hidden") || buttons[i].disabled) continue;
                buttons[i].focus();
                buttons[i].click();
                break;
            }
        };
        var names = buttons.map(function (button) {
            var target = button.getAttribute("page");
            button.onclick = function () { if (request) request(target); else { controller.select(target); ZUI.layout(); } };
            return target;
        });
        // Start only after the first selection. A click takes priority over the queue.
        var cursor = 0, timer = null;
        function schedule() {
            if (timer !== null || cursor >= names.length) return;
            timer = setTimeout(function () {
                timer = null;
                if (!document.body.contains(host)) return;
                while (cursor < names.length && host._zuiPages[names[cursor]]) ++cursor;
                if (cursor < names.length) {
                    try { prepare(names[cursor++],host,translate,options); }
                    finally { schedule(); }
                }
            },16);
        }
        var controller = new ZionJSTabStrip();
        $.extend(controller,{
            filter:function (match) {
                var visible = [];
                buttons.forEach(function (button,i) {
                    var show = !match || match(names[i],button.textContent);
                    if (show) visible.push(names[i]);
                    $(button).prop("hidden",!show);
                });
                strip.scrollTop = 0;
                return visible;
            },
            has:function (name) { return names.indexOf(name) >= 0; },
            prepare:function (name) {
                if (this.has(name)) return prepare(name,host,translate,options);
            },
            translate:function () {
                var pages = host._zuiPages || {};
                Object.keys(pages).forEach(function (key) { translateTree(pages[key],translate); });
            },
            select:function (name) {
                if (!this.has(name)) return;
                buttons.forEach(function (button, i) {
                    button.textContent = translate(button.getAttribute("i18n"));
                    $(button).toggleClass("selected",name === names[i]);
                });
                var panel = page(name,host,translate,options);
                schedule();
                return panel;
            }
        });
        strip._zuiTabs = controller;
        return controller;
    }
    ZUI.on("activate",mountTabs);
    ZUI.component("tabstrip", {
        mount:function (dom) {
            function controller() {
                if (!dom._zuiTabs) throw Error("Tab strip has no layout");
                return dom._zuiTabs;
            }
            return {
                bind:function (host,translate,request,options) {
                    if (host && host.jquery && host.length === 1) host = host[0];
                    if (!host || host.nodeType !== 1) throw Error("Expected one host element");
                    tabStrip(dom,host,translate,request,options);
                    return this;
                },
                filter:function (match) { return controller().filter(match); },
                has:function (name) { return controller().has(name); },
                select:function (name) { return controller().select(name); },
                prepare:function (name) { return controller().prepare(name); },
                translate:function () { controller().translate(); }
            };
        }
    });
    ZUI.tabstrip.panels = panels;
    ZUI.tabstrip.hosts = hosts;
    ZUI.tabstrip.page = page;
    ZUI.on("layout",function(root, shown) {
        shown(".zui-tablayout").forEach(function(host) {
            if (!host._zuiRestore) return;
            host.scrollLeft = host._zuiRestore[0];
            host.scrollTop = host._zuiRestore[1];
            host._zuiRestore = null;
        });
    });
});
