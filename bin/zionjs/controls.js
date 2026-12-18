// WKE's legacy WebKit has no HTMLTemplateElement. Detach before any id lookup.
(function (bank, ui, $) {
    "use strict";
    // The off-screen WKE paint path does not display the browser's title popup.
    // Resolve text at hover time, including labels and newly cloned rows.
    var tip = document.querySelector('[role="tooltip"]'), tipTimer, point;
    function hideTip() {
        clearTimeout(tipTimer);
        point = null;
        tip.setAttribute("hidden","");
    }
    function tipFor(node) {
        var fallback = "";
        for (; node && node.nodeType === 1; node = node.parentNode) {
            if (node.title) return node.title;
            var key = node.getAttribute("tooltip");
            if (key && ZI18N.has(key)) return ZT(key);
            if (node.tagName === "LABEL" && node.control && node.control.title) return node.control.title;
            if (node.tagName === "INPUT" || node.tagName === "SELECT") {
                var label = node.labels && node.labels[0];
                if (!label && node.parentNode) label = node.parentNode.querySelector("label");
                if (label && label.control === node) fallback = label.title || label.textContent;
                fallback = fallback || node.placeholder || "";
            }
            if (!fallback && (node.tagName === "BUTTON" || node.tagName === "LABEL" ||
                node.tagName === "TH" || node.tagName === "TD" || node.tagName === "LEGEND")) {
                var text = node.querySelector("[i18n]");
                fallback = (text || node).textContent;
            }
        }
        return fallback;
    }
    function revealTip() {
        if (!point || !document.body.contains(point.node) ||
            document.elementFromPoint(point.x, point.y) !== point.node) return hideTip();
        var text = tipFor(point.node);
        if (!text) return hideTip();
        tip.textContent = text;
        tip.removeAttribute("hidden");
        var x = Math.min(point.x+10,window.innerWidth-tip.offsetWidth-4);
        var y = point.y+19;
        if (y+tip.offsetHeight > window.innerHeight-4) y = point.y-tip.offsetHeight-5;
        tip.style.left = Math.max(4,x)+"px";
        tip.style.top = Math.max(4,y)+"px";
    }
    if (tip && typeof window.wkeCallNative === "function") {
        document.addEventListener("mousemove",function (e) {
            if (point && point.node === e.target && Math.abs(point.x-e.clientX) < 4 &&
                Math.abs(point.y-e.clientY) < 4) return;
            hideTip();
            if (e.buttons || cancelColumnDrag) return;
            point = {node:e.target,x:e.clientX,y:e.clientY};
            tipTimer = setTimeout(revealTip,450);
        },true);
        ["mousedown","mouseout","keydown","scroll","mousewheel"].forEach(function (event) {
            document.addEventListener(event,hideTip,true);
        });
        window.addEventListener("blur",hideTip,false);
        window.addEventListener("resize",hideTip,false);
    }
    var panels = Object.create(null), instances = Object.create(null);
    bank.parentNode.removeChild(bank);
    for (var i = 0; i < bank.children.length; i++) {
        var item = bank.children[i];
        if (item.hasAttribute("pages")) {
            for (var n = 0; n < item.children.length; n++) {
                var panel = item.children[n];
                if (!panel.id || panels[panel.id]) throw Error("Invalid panel id: " + panel.id);
                panels[panel.id] = panel;
            }
            continue;
        }
        if (item.id) instances[item.id] = item;
    }
    var tabs = document.querySelectorAll("[page]");
    for (var t = 0; t < tabs.length; t++) {
        var target = tabs[t].getAttribute("page");
        if (!Object.prototype.hasOwnProperty.call(panels, target)) throw Error("Unknown panel " + target);
    }
    function setup(scope) {
        var parts = scope.querySelectorAll("[fragment]");
        for (var i = 0; i < parts.length; ++i) {
            var node = parts[i], owner = node.parentNode, key = node.getAttribute("fragment");
            if (node.tagName === "TBODY") owner = owner.parentNode;
            var store = owner._zuiParts || (owner._zuiParts = {});
            if (store[key]) throw Error("Duplicate control part: " + key);
            store[key] = node.tagName === "TBODY" || key === "item" ? node.firstElementChild : node;
            node.parentNode.removeChild(node);
        }
    }
    setup(document);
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
    // Instances belong to the host. The same definition may also be used in a nested preview.
    function prepare(name, host, translate, options) {
        var cache = host._zuiPages || (host._zuiPages = Object.create(null));
        if (cache[name]) return cache[name];
        if (!Object.prototype.hasOwnProperty.call(panels,name)) throw Error("Unknown page " + name);
        var panel = panels[name].cloneNode(true);
        panel.setAttribute("hidden","");
        translateTree(panel, translate || ZT);
        setup(panel);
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
        return panel;
    }
    function page(name, host, translate, options) {
        var panel = prepare(name,host,translate,options), old = host._zuiCurrent;
        if (old === panel) return panel;
        closeMenu();
        if (cancelColumnDrag) cancelColumnDrag();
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
        return panel;
    }
    // Each ZUI document owns one window. Its controls also work without an app view.
    var titlebar = document.getElementById("titlebar");
    var minimize = titlebar && titlebar.querySelector("#minimize"), maximize = titlebar && titlebar.querySelector("#maximize");
    var close = titlebar && titlebar.querySelector("#close"), language = "zh-CN";
    window.sync = syncWindow;
    function syncWindow(locale) {
        if (locale) language = locale;
        if (!titlebar) return;
        var state = ZionJS.call("getWindowState",{}), zh = /^zh(?:[-_]|$)/i.test(language);
        if (state.maximized) document.documentElement.setAttribute("maximized", "");
        else document.documentElement.removeAttribute("maximized");
        if (maximize) maximize.className = state.maximized ? "restore" : "";
        if (minimize) minimize.title = ZT("window.minimize", zh ? "最小化" : "Minimize");
        if (maximize) maximize.title = state.maximized ? ZT("window.restore",zh ? "还原" : "Restore") : ZT("window.maximize",zh ? "最大化" : "Maximize");
        if (close) close.title = ZT("window.close",zh ? "关闭" : "Close");
    }
    [minimize,maximize,close].forEach(function (button) {
        if (!button) return;
        button.onclick = function () {
            ZionJS.call("window." + (button === maximize ? "toggleMaximize" : button.id));
        };
    });
    window.addEventListener("resize", function () {
        syncWindow();
        ZUI.layout();
        closeMenu();
    },false);
    function ZionJSTabStrip() {}
    function ZionJSMessageBox() {}
    function tabStrip(strip, host, translate, request, options) {
        translate = translate || ZT;
        var buttons = Array.prototype.slice.call(strip.children);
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
        return controller;
    }
    // A single active session per document. Controllers survive repeated opens.
    var builtin = instances["zui-okcancelbox"], activeBox = null;
    function finishBox(host, command) {
        if (!activeBox || activeBox.host !== host) return;
        var session = activeBox;
        activeBox = null;
        host.setAttribute("hidden","");
        closeMenu();
        if (session.focus && document.body.contains(session.focus)) session.focus.focus();
        // No writes after the callback: it can open the next step immediately.
        if (session.callback) session.callback(command);
    }
    document.addEventListener("keydown",function (e) {
        if (!activeBox) return;
        if (e.keyCode === 27) {
            e.preventDefault();
            e.stopPropagation();
            finishBox(activeBox.host,"cancel");
        } else if (e.keyCode === 9) {
            var controls = activeBox.host.querySelectorAll("button[invoke]:not([disabled])");
            if (!controls.length) return;
            var i = Array.prototype.indexOf.call(controls,document.activeElement);
            e.preventDefault();
            controls[(i + (e.shiftKey ? -1 : 1) + controls.length) % controls.length].focus();
        }
    },true);
    function messageBox(host, args) {
        if (!$(host).hasClass("zui-messagebox")) throw Error("Expected a messagebox");
        var box = host._zionBox;
        if (!box) {
            var content = host.querySelector(".zui-messagebox-body");
            var message = content.querySelector(".zui-messagebox-text"), buttons = host.querySelectorAll("button");
            if (!message) throw Error("Missing messagebox content");
            Array.prototype.forEach.call(buttons,function (button) {
                if (!button.getAttribute("invoke")) throw Error("Missing messagebox button command");
            });
            host.addEventListener("click",function (e) {
                for (var node=e.target;node && node!==host;node=node.parentNode) {
                    if (node.tagName==="BUTTON" && !node.disabled) {
                        finishBox(host,node.getAttribute("invoke"));
                        return;
                    }
                }
            },false);
            box = host._zionBox = new ZionJSMessageBox();
            box.dismiss = function () { finishBox(host,"dismiss"); };
            box.show = function (text,callback) {
                if (text && typeof text==="object") {
                    callback = text.callback;
                    text = text.text;
                }
                if (typeof text!=="string" || (callback!=null && typeof callback!=="function"))
                    throw Error("Expected message text and optional callback");
                var previous = activeBox;
                if (previous) previous.host.setAttribute("hidden","");
                var focus = previous ? previous.focus : document.activeElement;
                if (host===builtin && host.parentNode===bank) document.body.appendChild(host);
                closeMenu();
                message.textContent = text;
                translateTree(host);
                activeBox = {host:host,callback:callback,focus:focus};
                host.removeAttribute("hidden");
                var target = host.querySelector('button[invoke="cancel"]:not([disabled])') ||
                             host.querySelector('button:not([disabled])');
                if (target) target.focus();
                if (previous && previous.callback) previous.callback("dismiss");
                return box;
            };
        }
        return args.length ? box.show.apply(box,args) : box;
    }
    ui.messageBox = function () { return messageBox(builtin,arguments); };
    $.fn.messageBox = function () { return messageBox(element(this),arguments); };
    function bindValue(input, value, changed) {
        var target = input.getAttribute("output");
        var output = target && document.getElementById(target);
        // This WebKit drags range thumbs without focusing the input.
        if (input.type === "range") input.onmouseup = function (event) {
            if (event.button === 0) input.focus();
        };
        input.value = value;
        if (output) output.textContent = input.value;
        input.oninput = input.onchange = function () {
            if (output) output.textContent = input.value;
            changed(input.value);
        };
    }
    function setOptions(list, items, value, change) {
        clear(list);
        items.forEach(function (item) {
            var option = part(list,"option");
            option.textContent = item.displayName || item.name || item;
            option.value = item.name || item;
            list.appendChild(option);
        });
        list.value = value;
        list.onchange = change ? function () { change(list.value); } : null;
    }
    var popup = document.getElementById("menu");
    function closeMenu() {
        hideTip();
        if (!popup) return;
        popup.setAttribute("hidden","");
        clear(popup);
    }
    if (popup) {
        document.addEventListener("mousedown",function (event) {
            if (!popup.contains(event.target)) closeMenu();
        },false);
        window.addEventListener("blur",closeMenu,false);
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
    function menu(owner, event, record, choose) {
        event.preventDefault();
        closeMenu();
        var source = part(owner,"menu"), separator = null;
        Array.prototype.slice.call(source.children).forEach(function (button) {
            if (button.tagName === "HR") { separator = button; return; }
            try {
                if (!resolve(button,"visible",record,!button.hasAttribute("hidden")) ||
                    resolve(button,"hidden",record,false)) return;
                var mark = button.lastElementChild;
                if (resolve(button,"checked",record,!mark.hasAttribute("hidden"))) mark.removeAttribute("hidden");
                else mark.setAttribute("hidden","");
                button.disabled = !!resolve(button,"disabled",record,button.disabled);
            } catch (error) {
                ZionJS.log("error",error.message,"menubox");
                return;
            }
            if (separator && popup.children.length) popup.appendChild(separator);
            separator = null;
            button.onclick = function () {
                if (button.disabled) return;
                var action = button.getAttribute("invoke");
                closeMenu();
                choose(action,record);
            };
            popup.appendChild(button);
        });
        if (!popup.children.length) return;
        popup.removeAttribute("hidden");
        positionMenu(popup,event);
    }
    function editor(node) {
        if (!node || node.disabled) return false;
        return node.tagName === "TEXTAREA" || (node.tagName === "PRE" && node.hasAttribute("mode")) ||
            (node.tagName === "INPUT" && /^(text|search|password|tel|url)$/.test(node.type));
    }
    function selectText(node) {
        if (node.tagName !== "PRE") { node.select(); return; }
        var range = document.createRange(), selection = window.getSelection();
        range.selectNodeContents(node);
        selection.removeAllRanges();
        selection.addRange(range);
    }
    function hasSelection(node) {
        if (node.tagName !== "PRE") return node.selectionStart !== node.selectionEnd;
        var selection = window.getSelection();
        return !selection.isCollapsed && node.contains(selection.anchorNode) && node.contains(selection.focusNode);
    }
    document.addEventListener("keydown",function (event) {
        if (!editor(event.target)) return;
        closeMenu();
        // WKE handles Ctrl+C/X/V. Scope Select All to this box, including read-only text.
        if (event.ctrlKey && !event.altKey && !event.shiftKey && event.keyCode === 65) {
            event.preventDefault();
            selectText(event.target);
        }
    },false);
    document.addEventListener("contextmenu",function (event) {
        var node = event.target;
        if (!editor(node)) return;
        event.preventDefault();
        closeMenu();
        if (document.activeElement !== node) node.focus();
        var selected = hasSelection(node), readonly = node.readOnly || node.tagName === "PRE";
        var source = part(document.body,"edit-menu");
        Array.prototype.slice.call(source.children).forEach(function (button) {
            var command = button.getAttribute("invoke");
            if (!command) { popup.appendChild(button); return; }
            if (readonly && (command === "paste" || command === "cut")) return;
            var text = {"cut":"Cut","copy":"Copy","paste":"Paste","select-all":"Select all"};
            var token = "edit." + command;
            button.appendChild(document.createTextNode(ZT(token,text[command])));
            button.disabled = !selected && (command === "copy" || command === "cut");
            button.onmousedown = function (e) { e.preventDefault(); };
            button.onclick = function () {
                closeMenu();
                if (document.activeElement !== node || node.disabled) return;
                if (command === "select-all") selectText(node);
                else if (command === "paste" && !node.readOnly) {
                    if (!document.execCommand("paste",false,null) && window.wkeCallNative)
                        ZionJS.call("editorPaste",{});
                } else if (hasSelection(node)) document.execCommand(command,false,null);
            };
            popup.appendChild(button);
        });
        popup.removeAttribute("hidden");
        positionMenu(popup,event);
    },false);
    function bindCommand(control, record, invoke) {
        var action = control.getAttribute("invoke");
        if (!action || !invoke) return;
        if (control.type === "checkbox") {
            control.onchange = function () { invoke(action,record,control.checked); };
        } else {
            control.onclick = function (event) { event.stopPropagation(); invoke(action,record); };
        }
    }
    function rows(owner, records, options) {
        options = options || {};
        if (point && owner.contains(point.node)) hideTip();
        var grid = owner._zuiParts.row, body = grid ? columns(owner,options.widths,options.onColumnResize) : owner;
        clear(body);
        records.forEach(function (record) {
            var row = part(owner,grid ? "row" : "item");
            var fields = row.querySelectorAll("[field]");
            Array.prototype.forEach.call(fields,function (node) {
                var value = record[node.getAttribute("field")];
                var checkbox = node.querySelector("input[type=checkbox]");
                if (checkbox) checkbox.checked = !!value;
                else {
                    var text = value == null ? "" : String(value);
                    (node.querySelector("span") || node).textContent = text;
                    node.title = text;
                }
            });
            Array.prototype.forEach.call(row.querySelectorAll("[image]"),function (img) {
                var src = record[img.getAttribute("image")];
                if (/^data:image\//.test(src)) { img.src = src; img.removeAttribute("hidden"); }
            });
            Array.prototype.forEach.call(row.querySelectorAll("[invoke]"),function (node) {
                bindCommand(node,record,options.command);
            });
            function select() {
                var old = body.querySelector(".selected");
                if (old) old.className = old.className.replace(/\bselected\b/g, "");
                row.className += " selected";
            }
            if (options.selectable) row.onclick = select;
            if (owner._zuiParts.menu && options.choose) row.oncontextmenu = function (event) {
                if (options.selectable) select();
                menu(owner,event,record,options.choose);
            };
            body.appendChild(row);
            if (options.decorate) options.decorate(row, record);
            if (options.selected && options.selected(record)) { select(); row.scrollIntoView(false); }
        });
        if (grid && !records.length) {
            var empty = part(owner,"empty");
            empty.cells[0].colSpan = body.parentNode.tHead.rows[0].cells.length;
            body.appendChild(empty);
        }
        if (grid && !owner._zuiDragging) owner._zuiFit();
    }
    function clear(parent) {
        while (parent.firstChild) parent.removeChild(parent.firstChild);
    }
    function splitter(handle, left, initial, save) {
        var low = Number(handle.getAttribute("min-width")), high = Number(handle.getAttribute("max-width"));
        var width = initial >= low && initial <= high ? initial : Number(handle.getAttribute("initial-width"));
        function apply(value) {
            width = Math.min(high, Math.max(low, value));
            left.setAttribute("intrinsic-width", width);
            ZUI.layout();
        }
        var release = null;
        handle.onmousedown = function (event) {
            if (event.button !== 0 || release) return;
            event.preventDefault();
            var x = event.clientX, original = width;
            function move(e) { apply(original + e.clientX - x); }
            function finish() {
                document.removeEventListener("mousemove", move, true);
                document.removeEventListener("mouseup", finish, true);
                window.removeEventListener("blur", finish, true);
                release = null;
                if (width !== original) save(width);
            }
            release = finish;
            document.addEventListener("mousemove", move, true);
            document.addEventListener("mouseup", finish, true);
            window.addEventListener("blur", finish, true);
        };
        apply(width);
        return function () { if (release) release(); handle.onmousedown = null; };
    }
    function positionMenu(menu, event) {
        menu.style.left = Math.max(0, Math.min(event.clientX, window.innerWidth - menu.offsetWidth)) + "px";
        menu.style.top = Math.max(0, Math.min(event.clientY, window.innerHeight - menu.offsetHeight)) + "px";
    }
    var cancelColumnDrag = null;
    function columns(owner, saved, commit) {
        var table = owner.querySelector("table");
        var cols = table.querySelectorAll("col"), head = table.tHead;
        var cells = head.rows[0].cells, last = cells.length - 1;
        var values = String(saved || "").split(",").map(Number);
        if (values.length !== cols.length || !values.every(function (v) {
            return v >= 60 && v <= 4000 && v === Math.floor(v);
        })) values = null;

        // The last column absorbs unclaimed space. Old WKE ignores min-width
        // on a fixed-layout table, so use an explicit width for overflow.
        function paint(widths) {
            // Keep a complete percentage distribution in CSS to avoid rounding
            // individual tracks up to a total wider than the viewport.
            var sum = 0, available = owner.clientWidth, percent = 0;
            var declared = !widths && Array.prototype.map.call(cols,function (col) {
                var value = col.getAttribute("column-width") || "0";
                percent = /%$/.test(value) ? percent + parseFloat(value) : NaN;
                return value;
            });
            var proportional = declared && Math.abs(percent - 100) < 0.000001;
            for (var i=0; i<cols.length; ++i) {
                var n = widths ? widths[i] : ZUI.pixels(declared[i],available);
                var width = proportional ? declared[i] : i === last ? "" : n+"px";
                if (cols[i].style.width !== width) cols[i].style.width = width;
                sum += n;
            }
            var target = !proportional && sum > available ? sum+"px" : "100%";
            if (target !== table.style.width) table.style.width = target;
        }
        function edge(x) {
            for (var i=0; i<cells.length; i++) {
                if (Math.abs(cells[i].getBoundingClientRect().right-x) <= 5) return i;
            }
            return -1;
        }
        if (!owner._zuiDragging) {
            owner._zuiFit = function () { paint(values); };
            owner._zuiFit();
        }
        if (!commit || owner.getAttribute("resizable") !== "true") return table.tBodies[0];
        head.onmousemove = function (e) {
            head.style.cursor = edge(e.clientX) < 0 ? "" : "col-resize";
        };
        head.onmousedown = function (e) {
            var index = edge(e.clientX);
            if (index < 0 || e.button !== 0 || cancelColumnDrag) return;
            e.preventDefault();
            var start = e.clientX, original = [], current = null;
            for (var i=0; i<cells.length; i++) original.push(cells[i].offsetWidth);
            owner._zuiDragging = true;
            function clamp(value) { return Math.max(60,Math.min(4000,value)); }
            function move(ev) {
                var next = clamp(original[index] + Math.round(ev.clientX - start));
                var delta = next - original[index];
                if (!delta) { current = null; paint(values); return; }
                current = original.slice();
                current[index] = next;
                if (index !== last) current[last] = clamp(original[last] - delta);
                paint(current);
            }
            function finish(cancelled) {
                document.removeEventListener("mousemove",move,true);
                document.removeEventListener("mouseup",up,true);
                document.removeEventListener("keydown",key,true);
                window.removeEventListener("blur",cancel,true);
                owner._zuiDragging = false;
                cancelColumnDrag = null;
                head.style.cursor = "";
                if (!cancelled && current) {
                    values = current;
                    commit(owner.getAttribute("widths"),values.join(","));
                }
                paint(values);
            }
            function cancel() { finish(true); }
            function key(ev) { if (ev.keyCode === 27) cancel(); }
            function up(ev) { if (ev.button === 0) { move(ev); finish(false); } }
            cancelColumnDrag = cancel;
            document.addEventListener("mousemove",move,true);
            document.addEventListener("mouseup",up,true);
            document.addEventListener("keydown",key,true);
            window.addEventListener("blur",cancel,true);
        };
        return table.tBodies[0];
    }
    // Namespace calls take a DOM element or a single jQuery match.
    // Collection mutators run once per match; controllers require one owner.
    function element(value) {
        if (value && value.jquery) {
            if (value.length !== 1) throw Error("Expected one element, got " + value.length);
            value = value[0];
        }
        if (!value || !value.nodeType) throw Error("Expected a DOM node");
        return value;
    }
    function expose(name, fn, pair, controller) {
        ui[name] = function (node, other) {
            arguments[0] = element(node);
            if (pair) arguments[1] = element(other);
            return fn.apply(null,arguments);
        };
        $.fn[name] = function () {
            var args = Array.prototype.slice.call(arguments);
            if (controller) return ui[name].apply(null,[this].concat(args));
            return this.each(function () { ui[name].apply(null,[this].concat(args)); });
        };
    }
    expose("tie",bindValue);
    expose("options",setOptions);
    expose("rows",rows);
    expose("translate",translateTree);
    expose("tabStrip",tabStrip,true,true);
    expose("splitter",splitter,true,true);
    ui.closeMenu = closeMenu;
    // Internal template expansion for nested previews.
    Object.defineProperty(ZionJS,"_page",{value:page});
}(document.getElementById("zui-templates"),ZUI,jQuery));
