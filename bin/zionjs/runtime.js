// WKE's legacy WebKit has no HTMLTemplateElement. Detach before any id lookup.
(function (bank, ui, $) {
    "use strict";
    var instances = Object.create(null), hooks = Object.create(null);
    $(bank).detach().children("[id]").each(function () { instances[this.id]=this; });
    function on(name, handler) {
        (hooks[name] || (hooks[name]=[])).push(handler);
    }
    function emit(name, arg) {
        (hooks[name] || []).forEach(function (handler) { handler(arg); });
    }
    function setup(scope) {
        var parts = scope.querySelectorAll("[fragment]");
        for (var i = 0; i < parts.length; ++i) {
            var node = parts[i], owner = node.parentNode, key = node.getAttribute("fragment");
            if (node.hasAttribute("fragment-owner")) owner=$(node).closest(node.getAttribute("fragment-owner"))[0];
            if (!owner) throw Error("Missing fragment owner: "+key);
            var store = owner._zuiParts || (owner._zuiParts = {});
            if (store[key]) throw Error("Duplicate control part: " + key);
            node.removeAttribute("fragment");
            store[key] = node.hasAttribute("fragment-first") ? node.firstElementChild : node;
            node.parentNode.removeChild(node);
        }
        mountControls(scope);
    }
    function notify(node,type,detail) {
        var event = document.createEvent("Event");
        event.initEvent(type,true,false);
        event.detail = detail;
        node.dispatchEvent(event);
    }
    var definitions = Object.create(null);
    function instance(node, name) {
        var state = element(node)._zuiInstance;
        if (!state || !state.api || (name && state.name !== name))
            throw Error("Expected a mounted " + (name || "component"));
        return state.api;
    }
    ui.component = function (name, definition) {
        if (!/^[a-z][a-z0-9_-]*$/.test(name) || !definition || typeof definition.mount !== "function")
            throw Error("Invalid component: " + name);
        var alias = "$" + name;
        if (definitions[name] || alias in window || name in $.fn)
            throw Error("Component name in use: " + name);
        function get(target) {
            if (target === undefined && definition.defaultRoot) {
                target = definition.defaultRoot;
                if (!target._zuiInstance) setup(target);
            }
            return instance(typeof target === "string" ? $(document).find(target) : target, name);
        }
        Object.defineProperty($.fn, name, {get:function () { return get(this); }});
        Object.defineProperty(window, alias, {value:get});
        definitions[name] = definition;
    };
    function mountControl(node) {
        if (node._zuiInstance) return;
        var name = node.getAttribute("zui-init"), definition = definitions[name];
        if (!definition) return; // A dependency script need not register an instance.
        var state = node._zuiInstance = {name:name, context:{}};
        try {
            var api = definition.mount.call(state.context,node) || {};
            // A controller may be reused when the same DOM node is remounted.
            var descriptor = Object.getOwnPropertyDescriptor(api,"dom");
            if (!descriptor) {
                if ("dom" in api) throw Error("Reserved component property: dom");
                Object.defineProperty(api,"dom",{value:$(node)});
            } else if (descriptor.configurable || descriptor.writable ||
                       !descriptor.value || !descriptor.value.jquery || descriptor.value[0] !== node) {
                throw Error("Reserved component property: dom");
            }
            state.api = api;
        }
        catch (e) { delete node._zuiInstance; throw e; }
    }
    ui.update = function (node, changes) {
        node = element(node);
        var state = node._zuiInstance;
        if (!state || !state.api) throw Error("Expected a mounted component");
        var update = definitions[state.name].update;
        if (update) update.call(state.context,node,changes);
    };
    ui.unmount = function (scope) {
        scope = element(scope);
        function release(node) {
            var state = node._zuiInstance;
            if (!state) return;
            var dispose = definitions[state.name].unmount;
            delete node._zuiInstance;
            if (dispose) dispose.call(state.context,node);
        }
        var nodes = scope.querySelectorAll("[zui-init]");
        for (var i=nodes.length-1; i>=0; --i) release(nodes[i]);
        release(scope);
    };
    function mountControls(scope) {
        if (scope.nodeType===1) mountControl(scope);
        Array.prototype.forEach.call(scope.querySelectorAll("[zui-init]"),mountControl);
    }
    function part(owner, key) {
        var source = owner._zuiParts && owner._zuiParts[key];
        if (!source) throw Error("Missing " + key + " on " + owner.id);
        var clone = source.cloneNode(true);
        translateTree(clone, ZT);
        return clone;
    }
    function translateTree(copy, translate) {
        translate = translate || ZT;
        if (translate) {
            ["i18n","placeholder","tooltip"].forEach(function (key) {
                var nodes = copy.querySelectorAll("[" + key + "]");
                var prop = key === "i18n" ? "textContent" : key === "tooltip" ? "title" : "placeholder";
                for (var j=0;j<nodes.length;j++) {
                    var original = key === "placeholder" && nodes[j].__ziPh || nodes[j].getAttribute(key);
                    if (key === "placeholder") nodes[j].__ziPh = original;
                    nodes[j][prop] = translate(original);
                }
            });
        }
    }
    function bindValue(input, value, changed) {
        input.value = value;
        notify(input,"valuechange",input.value);
        input.oninput = input.onchange = function (event) {
            if (!event) notify(input,"valuechange",input.value);
            if (changed) changed(input.value);
        };
    }
    // Only trusted declarations supply code. Runtime data is always an argument.
    var expressions = Object.create(null), scopes = Object.create(null);
    var own = Object.prototype.hasOwnProperty;
    function localFunctions(dom) {
        var id = dom.getAttribute("zui-scope");
        if (!id) return null;
        if (own.call(scopes,id)) return scopes[id];
        var names = [], methods = Object.create(null), attrs = dom.attributes;
        for (var i=0; i<attrs.length; ++i) {
            if (!/-if$/.test(attrs[i].name)) continue;
            var match = /^call:([a-zA-Z_$][\w$]*)$/.exec(attrs[i].value);
            if (match && names.indexOf(match[1])<0) names.push(match[1]);
        }
        // Shadow global candidates with undefined parameters during registration.
        // Function declarations in this scope replace the corresponding parameters.
        var body = '"use strict";\n' + dom.getAttribute("zui-embed") +
                   '\n;return [' + names.join(",") + '];';
        var values = Function.apply(null,names.concat(body))();
        for (var n=0; n<names.length; ++n) {
            if (values[n] !== undefined) methods[names[n]] = values[n];
        }
        scopes[id] = methods;
        return methods;
    }
    function resolve(dom, name, data, fallback) {
        dom = element(dom);
        var spec = dom.getAttribute(name+"-if");
        if (spec === null) return fallback;
        try {
            var key = spec.slice(5), fn;
            switch (spec.slice(0,5)) {
            case "attr:":
                return dom.getAttribute(key);
            case "eval:":
                fn = expressions[key];
                if (!fn) {
                    fn = new Function("data", '"use strict";return (\n'+key+'\n);');
                    expressions[key] = fn;
                }
                return fn.call(dom,data);
            case "call:":
                if (!/^[a-zA-Z_$][\w$]*$/.test(key)) throw Error("Expected a function name");
                var methods = localFunctions(dom);
                if (methods && own.call(methods,key)) fn = methods[key];
                else if (own.call(window,key)) fn = window[key];
                if (typeof fn !== "function") throw Error("Unknown function "+key);
                return fn.call(dom,dom,data);
            default:
                throw Error("Unknown binding");
            }
        } catch (error) {
            throw Error((dom.id || dom.getAttribute("invoke") || dom.tagName) +
                        " " + name + "=" + spec + ": " + error.message);
        }
    }
    ui.resolve = resolve;
    function clear(parent) {
        while (parent.firstChild) parent.removeChild(parent.firstChild);
    }
    // Namespace calls take a DOM element or a single jQuery match.
    // Collection mutators run once per match.
    function element(value) {
        if (value && value.jquery) {
            if (value.length !== 1) throw Error("Expected one element, got " + value.length);
            value = value[0];
        }
        if (!value || !value.nodeType) throw Error("Expected a DOM node");
        return value;
    }
    function expose(name, fn) {
        ui[name] = function (node) {
            arguments[0] = element(node);
            return fn.apply(null,arguments);
        };
        $.fn[name] = function () {
            var args = Array.prototype.slice.call(arguments);
            return this.each(function () { ui[name].apply(null,[this].concat(args)); });
        };
    }
    ui.mount = function(scope,activate) {
        scope = scope ? element(scope) : document;
        setup(scope);
        if (activate) emit("activate",scope);
    };
    expose("tie",bindValue);
    expose("translate",translateTree);

    // Shared module exports stay separate from public UI methods and per-node state.
    var modules = Object.create(null);
    function provide(name, value) {
        if (name in modules) throw Error("Duplicate module: " + name);
        modules[name] = value;
    }
    function requireModule(name) {
        if (!(name in modules)) throw Error("Missing module: " + name);
        return modules[name];
    }
    var runtime = {provide:provide, require:requireModule, bank:bank, instances:instances, element:element,
               notify:notify, part:part, clear:clear, mount:setup, mountControls:mountControls,
               on:on, emit:emit, engines:Object.create(null)};
    ui.install = function (install) { install(runtime); };
}( $("#zui-templates")[0],ZUI,jQuery ));
