// Loaded only for debug documents, before component and application scripts.
(function (global, ui, $) {
    "use strict";
    var records = [], dropped = 0, serial = 0, selected = null, picking = false;
    var lastRect, selection, highlighted = null, lastMove = 0, lastScroll = 0;
    function identify(node) {
        if (!node || node.nodeType !== 1) return "";
        if (!node._zionDevID) node._zionDevID = ++serial;
        return (node.getAttribute("zui-init") || node.tagName.toLowerCase()) +
            (node.id ? "#" + node.id : "") + " · " + node._zionDevID;
    }
    function note(kind, name, node, detail) {
        if (node && node.jquery) node = node[0];
        var now = Date.now();
        if (name === "mousemove") {
            if (now - lastMove < 100) return;
            lastMove = now;
        }
        if (name === "scroll") {
            if (now - lastScroll < 100) return;
            lastScroll = now;
        }
        if (records.length >= 500) { ++dropped; return; }
        var action = detail && typeof detail.action === "string" ? detail.action : "";
        if (!action && node && node.getAttribute) action = node.getAttribute("invoke") || "";
        if (typeof detail === "number" || typeof detail === "boolean") action = String(detail);
        if (node && node.tagName === "INPUT" && node.type === "checkbox") action = "checked=" + node.checked;
        var label = identify(node);
        records.push([now, kind, name, label, action, origin(node), label ? node._zionDevID : 0]);
    }
    function origin(node) {
        while (node && node.getAttribute) {
            var id = node.getAttribute("data-z-source");
            if (id) return Number(id);
            node = node.parentNode;
        }
        return 0;
    }
    function wrap(object, key, before) {
        var fn = object[key];
        object[key] = function () {
            try { before.apply(this, arguments); } catch (ignored) {}
            return fn.apply(this, arguments);
        };
    }
    wrap(ui, "emit", function (name, node) {
        if (name !== "measure") note("ZUI", name, node);
    });
    // ZUI.notify and internal value bindings dispatch real custom events.
    // Observe these once, even for non-bubbling events on a component root.
    var observed = {};
    if (global.Element && Element.prototype.dispatchEvent) {
        wrap(Element.prototype, "dispatchEvent", function (event) {
            if (!observed[event.type]) note("Component", event.type, this, event.detail);
        });
    } else {
        wrap(ui, "notify", function (node, name, detail) { note("Component", name, node, detail); });
    }
    wrap($.event, "trigger", function (event, args, node) {
        note("jQuery", event.type || event, node, args && args[0]);
    });
    wrap(global, "wkeCallNative", function (name) { note("Native", name); });
    wrap(global, "__zionjsEvent", function (name) { note("From host", name); });
    wrap(global.ZionJS, "log", function (level, message) {
        note("Log", String(arguments.length === 1 ? level : message).slice(0,1024));
    });
    function overlay(name, color, fill) {
        var el = document.createElement("div");
        el.setAttribute("data-z-overlay", name);
        el.style.cssText = "display:none;pointer-events:none;position:fixed;z-index:2147483646;" +
            "border:2px solid "+color+";background:"+fill+";box-sizing:border-box;";
        document.body.appendChild(el);
        return el;
    }
    var box = overlay("selected", "#0077dc", "rgba(0,128,255,.14)");
    var hoverBox = overlay("hover", "#df7900", "rgba(255,174,0,.18)");
    box.style.zIndex="2147483647";
    function draw(node, layer) {
        if (!node || !document.body.contains(node)) {
            if (layer.style.display !== "none") layer.style.display = "none";
            return;
        }
        var r = node.getBoundingClientRect();
        var bounds = [r.left, r.top, r.width, r.height];
        var key = bounds.join(",");
        if (layer._bounds !== key || layer.style.display === "none") {
            layer.style.display = r.width && r.height ? "block" : "none";
            layer.style.left = r.left + "px";
            layer.style.top = r.top + "px";
            layer.style.width = r.width + "px";
            layer.style.height = r.height + "px";
            layer._bounds = key;
        }
        if (layer === box) lastRect = key;
        return bounds;
    }
    function visible(index) {
        var nodes = document.querySelectorAll('[data-z-source="' + Number(index) + '"]');
        for (var i=0;i<nodes.length;++i) {
            if (nodes[i].offsetWidth && nodes[i].offsetHeight) return nodes[i];
        }
        return null;
    }
    function hover(index) {
        highlighted = index ? visible(index) : null;
        draw(highlighted===selected ? null : highlighted, hoverBox);
    }
    function geometry(node) {
        var css = getComputedStyle(node, null);
        function sides(prefix, suffix) {
            return ["top","right","bottom","left"].map(function (side) {
                return parseFloat(css.getPropertyValue(prefix+"-"+side+(suffix || ""))) || 0;
            });
        }
        var padding = sides("padding");
        return {margin:sides("margin"), border:sides("border","-width"), padding:padding,
            content:[Math.max(0,node.clientWidth-padding[1]-padding[3]),
                     Math.max(0,node.clientHeight-padding[0]-padding[2])]};
    }
    function values(node) {
        var r=node.getBoundingClientRect(), result=Object.create(null);
        $.each(node.attributes,function (_,a) {
            if (!/^data-z-|^zui-embed$|^style$|^value$/i.test(a.name)) result[a.name]=a.value;
        });
        result.width=r.width;
        result.height=r.height;
        result.x=r.left;
        result.y=r.top;
        result.visible=!!(r.width && r.height);
        if ("disabled" in node) result.disabled=node.disabled;
        if (/^(checkbox|radio)$/.test(node.type)) result.checked=node.checked;
        if ("value" in node && node.type!=="password") result.value=node.value;
        if (node.hasAttribute("invoke")) result.command=node.getAttribute("invoke");
        return result;
    }
    // WKE returns the rules that match the element's current state. Resolve
    // each file from the next end marker in its (possibly merged) sheet.
    function fileOf(rule) {
        var sheet=rule.parentStyleSheet;
        if (!sheet) return "";
        while (rule.parentRule) rule=rule.parentRule;
        var list=sheet.cssRules, start=Array.prototype.indexOf.call(list,rule);
        if (start<0) return "";
        for (var i=start+1;i<list.length;i++) {
            var match=/^html\[data-z-sheet="((?:%[0-9A-F]{2})+)"\]$/.exec(list[i].selectorText || "");
            if (match) return decodeURIComponent(match[1]);
        }
        return sheet.href || "";
    }
    function declarations(style) {
        var items=[];
        for (var i=0;i<style.length;i++) {
            var name=style[i], value=style.getPropertyValue(name);
            items.push([name,value,style.getPropertyPriority(name)]);
        }
        return items;
    }
    function styles(mode) {
        var result={mode:mode,items:[]};
        if (selected && document.body.contains(selected)) {
            result.target=identify(selected);
            if (mode==="computed") {
                result.items=declarations(getComputedStyle(selected,null));
            } else {
                if (selected.style.length) result.items.push({
                    selector:"element.style",file:"",properties:declarations(selected.style)
                });
                var matched=global.getMatchedCSSRules(selected,"") || [];
                for (var i=matched.length-1;i>=0;i--) {
                    var rule=matched[i], file="";
                    try { file=fileOf(rule); } catch (ignored) {}
                    result.items.push({id:ruleId(rule),selector:rule.selectorText,file:file,properties:declarations(rule.style)});
                }
            }
        }
        return JSON.stringify(result);
    }

    // Each editor session owns a reversible change in this WebView only.
    var editSession=null, matchedStyles=[], styleSerial=0;
    function ruleId(rule) {
        var i=matchedStyles.indexOf(rule);
        if (i<0) i=matchedStyles.push(rule)-1;
        return styleSerial+":"+i;
    }
    function targetStyle(id) {
        if (!id) return selected.style;
        var pair=id.split(":"), rule=matchedStyles[Number(pair[1])];
        if (!rule || String(styleSerial)!==pair[0] || !rule.parentStyleSheet ||
                !rule.parentStyleSheet.ownerNode || !document.documentElement.contains(rule.parentStyleSheet.ownerNode))
            throw Error("Rule no longer available");
        return rule.style;
    }
    function changeStyle(style,key) {
        if (!/^-?[a-z][a-z0-9-]*$/i.test(key)) throw Error("Invalid CSS name");
        var original=style.cssText;
        return {
            restore:function () { style.cssText=original; },
            apply:function (value,remove) {
                var important=/\s*!important\s*$/i;
                if (remove) { style.removeProperty(key); return; }
                var probe=document.createElement("div").style;
                var raw=value.replace(important,""), priority=important.test(value)?"important":"";
                probe.setProperty(key,raw,priority);
                if (!probe.length) throw Error("Invalid CSS value");
                style.setProperty(key,raw,priority);
            }
        };
    }
    // x/y are viewport coordinates. Offset the rendered instance rather than
    // writing fictitious layout attributes or changing sibling allocation.
    function coordinate(node,key) {
        var state=node._zionPosition;
        if (!state) {
            var computed=getComputedStyle(node,null).webkitTransform;
            state=node._zionPosition={x:0,y:0,base:computed && computed!=="none" ? " "+computed : "",
                original:node.style.webkitTransform || ""};
        }
        var original=state[key];
        function move(delta) {
            state[key]=delta;
            node.style.webkitTransform=state.x || state.y ?
                "translate("+state.x+"px,"+state.y+"px)"+state.base : state.original;
        }
        return {
            restore:function () { move(original); },
            apply:function (value,remove) {
                if (remove) { move(0); return; }
                if (!/^-?(?:\d+\.?\d*|\.\d+)(?:px)?$/.test(value) || !isFinite(parseFloat(value)))
                    throw Error("Expected a pixel coordinate");
                var r=node.getBoundingClientRect();
                move(state[key]+parseFloat(value)-(key==="x"?r.left:r.top));
            }
        };
    }
    function changeAttribute(node,key) {
        if (key==="x" || key==="y") return coordinate(node,key);
        if (!/^[a-z][a-z0-9-]*$/.test(key) || /^(on|data-z-|zui-)/.test(key) ||
                /^(style|src|href|type|field|page|layout-engine|axis)$/.test(key))
            throw Error("Read-only attribute");
        if (key==="command") key="invoke";
        var visible=key==="visible";
        if (visible) key="hidden";
        var original=node.getAttribute(key);
        var property=/^(value|checked|disabled|selected)$/.test(key) && key in node;
        if (key==="value" && node.type==="password") throw Error("Read-only attribute");
        var changes=node._zionEdited || (node._zionEdited=Object.create(null));
        var previous=changes[key];
        var old=property ? node[key] : null;
        function set(value) {
            if (value===null) node.removeAttribute(key);
            else node.setAttribute(key,value);
        }
        return {
            restore:function () {
                set(original);
                if (property) node[key]=old;
                if (previous===undefined) delete changes[key];
                else changes[key]=previous;
            },
            apply:function (value,remove) {
                if (key==="id" && !remove) {
                    var other=value && $("#"+$.escapeSelector(value))[0];
                    if (!value || /\s/.test(value) || (other && other!==node)) throw Error("Expected a unique ID");
                }
                if (!remove && /^(width|height|intrinsic-width|intrinsic-height)$/.test(key) &&
                        !/^(auto|fill|\d+(\.\d+)?(%|px)?)$/.test(value)) throw Error("Invalid size");
                if (!remove && /^(spacing|minimum|row-gap|column-gap|column-width|columns)$/.test(key) &&
                        !/^\d+(\.\d+)?$/.test(value)) throw Error("Invalid number");
                if (!remove && /^(inset|padding)$/.test(key) &&
                        !/^-?\d+( -?\d+){0,3}$/.test(value)) throw Error("Invalid edges");
                if (/^(checked|hidden|disabled|readonly|selected)$/.test(key)) {
                    if (!remove && !/^(true|false|0|1)$/i.test(value)) throw Error("Use true or false");
                    var yes=!remove && /^(true|1)$/i.test(value);
                    if (visible && !remove) yes=!yes;
                    set(yes ? key : null);
                    if (property) node[key]=yes;
                } else {
                    set(remove ? null : value);
                    if (property) node[key]=remove ? "" : value;
                }
                if (remove) delete changes[key];
                else changes[key]=value;
            }
        };
    }
    function edit(req) {
        function answer(error) {
            return JSON.stringify({id:req.id,op:req.op,error:error || ""});
        }
        try {
            if (req.op==="cancel") {
                if (editSession && editSession.id===req.id) {
                    editSession.restore();
                    if (editSession.relayout) ui.layout();
                    editSession=null;
                    global.ZionDevTools.refresh();
                }
                return answer();
            }
            if (!selected || selected._zionDevID!==req.instance || !document.body.contains(selected))
                return answer("Select the element again");
            var key=String(req.key || "").trim().toLowerCase();
            if (!editSession || editSession.id!==req.id || editSession.key!==key) {
                if (editSession) editSession.restore();
                editSession=null;
                var owner=$(selected).closest("[data-z-source]")[0] || selected;
                var change=req.kind==="attribute" ? changeAttribute(owner,key) : changeStyle(targetStyle(req.rule),key);
                change.id=req.id;
                change.key=key;
                change.relayout=req.kind==="attribute" ? key!=="x" && key!=="y" : !!req.rule;
                editSession=change;
            }
            try {
                editSession.apply(String(req.value),req.op==="remove");
                // A layout pass writes inline dimensions. Leave direct CSS edits
                // in place until the next real layout instead of undoing them here.
                if (editSession.relayout) ui.layout();
            } catch (error) {
                editSession.restore();
                if (editSession.relayout) ui.layout();
                global.ZionDevTools.refresh();
                throw error;
            }
            if (req.op!=="preview") editSession=null;
            global.ZionDevTools.refresh();
            return answer();
        } catch (error) {
            if (req.op==="blur" && editSession && editSession.id===req.id) editSession=null;
            return answer(error.message || String(error));
        }
    }


    function execute(code) {
        try {
            var value = global.eval(code), text;
            if (value && value.nodeType === 1) text = value.outerHTML;
            else if (typeof value === "object") {
                try { text=JSON.stringify(value,null,2); } catch (ignored) {}
            }
            if (text === undefined) text=String(value);
            return JSON.stringify({kind:"result",text:text.slice(0,16000)});
        } catch (e) {
            return JSON.stringify({kind:"error",text:String(e)});
        }
    }
    var root = document.querySelector("[layout-root]");
    if (root) {
        root.setAttribute("data-z-source", "1");
        root.setAttribute("data-z-template", document.body.getAttribute("data-z-template") || "");
        document.body.removeAttribute("data-z-source");
        document.body.removeAttribute("data-z-template");
    }
    function select(node, refresh) {
        if (!node || node === box) return;
        if (selected!==node) {
            matchedStyles=[];
            ++styleSerial;
        }
        selected = node;
        global.$0=node;
        if (!refresh) note("Inspect", "select", node);
        var owner = $(node).closest("[data-z-source]")[0] || node;
        var clone = owner.cloneNode(true);
        if (clone.tagName === "INPUT") clone.removeAttribute("value");
        $(clone).find("script,style").remove();
        $(clone).find("input,textarea").addBack("input,textarea").removeAttr("value").filter("textarea").text("");
        var path = [], p = node;
        while (p && p.nodeType === 1) {
            path.unshift(identify(p));
            p = p.parentNode;
        }
        $(clone).find("[data-z-source]").addBack().removeAttr("data-z-source data-z-template");
        selection = {instance:node._zionDevID, source:origin(node), path:path.join("  >  "), target:identify(node),
            template:owner.getAttribute("data-z-template") || "", rect:draw(node,box), model:geometry(node), values:values(owner),
            rules:owner._zionLayoutRules || {}, edits:owner._zionEdited || {},
            client:[owner.clientWidth, owner.clientHeight], scroll:[owner.scrollWidth,owner.scrollHeight],
            html:clone.outerHTML.substring(0,12000)};
    }
    function pick(enable) {
        picking = enable;
        hover(0);
    }
    function capture(e) {
        if (e.type === "keydown" && e.ctrlKey && e.shiftKey && e.keyCode === 67) {
            e.preventDefault(); e.stopImmediatePropagation(); pick(!picking); return;
        }
        if (picking && e.type === "keydown" && e.keyCode === 27) {
            e.preventDefault(); e.stopImmediatePropagation(); pick(false); return;
        }
        if (picking && /^(mouse|click|dblclick|contextmenu|dragstart)/.test(e.type)) {
            e.stopImmediatePropagation();
            e.preventDefault();
            if (e.type === "mousemove") { highlighted=e.target; draw(highlighted,hoverBox); }
            if (e.type === "click") { pick(false); select(e.target); }
            return;
        }
        note("DOM", e.type, e.target);
    }
    ("click dblclick contextmenu mousedown mouseup mousemove mouseover mouseout wheel mousewheel " +
     "input change focus blur keydown keyup scroll submit reset select dragstart dragend drop").split(" ")
        .forEach(function (name) { observed[name] = true; global.addEventListener(name, capture, true); });
    function tabState() {
        var pages = [];
        $(".zui-tabstrip [page].selected").each(function () {
            if (this.offsetWidth) pages.push(this.getAttribute("page"));
        });
        return JSON.stringify(pages);
    }
    function restore(pages) {
        pages.forEach(function (name) {
            $(".zui-tabstrip [page]").each(function () {
                if (this.offsetWidth && this.getAttribute("page")===name && !$(this).hasClass("selected")) {
                    this.click();
                    return false;
                }
            });
        });
    }
    var currentLanguage = ZionJS.call("zionjs.language").language;
    $(document).on("zion-language",function (_,lang) { currentLanguage=lang; });
    var pass=0;
    function layoutRules(node) {
        if (node._zionLayoutPass!==pass) {
            node._zionLayoutPass=pass;
            node._zionLayoutRules=Object.create(null);
        }
        return node._zionLayoutRules;
    }
    global.ZionDevTools = {
        theme:function (name) {
            try { ui.theme(name); this.refresh(); }
            catch (error) { console.error(error.message); }
            return ui.theme();
        },
        hover:hover,
        execute:execute,
        edit:edit,
        styles:styles,
        refresh:function () { if (selected && document.body.contains(selected)) select(selected,true); },
        tracePass:function (layout) {
            return function () {
                ++pass;
                return layout.apply(this,arguments);
            };
        },
        traceBox:function (position) {
            return function (node,x,y,width,height) {
                var parent=node.parentNode, rules=layoutRules(node);
                if (!parent.hasAttribute("layout-engine")) {
                    var horizontal=parent.getAttribute("axis")==="horizontal";
                    var cross=horizontal ? "height" : "width";
                    var allocated=horizontal ? height : width;
                    rules[cross]=[allocated==null ? "auto" : "fill","parent"];
                }
                return position.apply(this,arguments);
            };
        },
        traceLayout:function (resolve) {
            return function (node,key,fallback,override) {
                var value=resolve(node,key,fallback,override);
                if (fallback !== undefined) {
                    var rules=layoutRules(node);
                    var source=override ? "intrinsic-"+key : node.getAttribute(key) ? "attribute" : "default";
                    rules[key]=[value,source];
                }
                return value;
            };
        },
        tabState:tabState,
        restore:restore,
        detach:function () {
            pick(false);
            selected=global.$0=selection=lastRect=null;
            draw(null,box);
            this.lastLanguage=this.lastTheme=null;
        },
        pick:pick,
        picking:function () { return picking; },
        inspect:function (index, instance) {
            if (instance) {
                var all = document.getElementsByTagName("*");
                for (var j=0;j<all.length;++j) {
                    if (all[j]._zionDevID===instance && all[j].offsetWidth && all[j].offsetHeight) {
                        pick(false); select(all[j]); return true;
                    }
                }
                return false;
            }
            var match = visible(index);
            if (match) { pick(false); select(match); return true; }
            selected=global.$0=null;
            draw(null,box);
            return false;
        },
        drain:function () {
            if (highlighted) draw(highlighted===selected ? null : highlighted,hoverBox);
            if (selected) {
                var previous = lastRect;
                if (!draw(selected,box)) { selected = global.$0 = null; selection = {gone:true}; }
                else if (previous !== lastRect || records.some(function (item) {
                    return /^(input|change|valuechange|layout|click|command)$/.test(item[2]);
                })) select(selected,true);
            }
            var theme=ui.theme();
            if (!records.length && !selection && picking === this.lastPicking &&
                    this.lastTheme===theme && this.lastLanguage===currentLanguage) return "";
            this.lastTheme=theme;
            this.lastLanguage=currentLanguage;
            this.lastPicking = picking;
            var batch = {theme:theme, language:currentLanguage, events:records, dropped:dropped, picking:picking, selection:selection};
            records = []; dropped = 0; selection = null;
            return JSON.stringify(batch);
        }
    };
}(window, ZUI, jQuery));
