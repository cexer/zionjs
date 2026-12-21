// WKE ES5 layout. Track sizes belong to the direct parent, not to page ids.
ZUI.install(function () {
    "use strict";
    var each = Array.prototype.forEach;
    function attr(node, key, fallback, override) {
        return override || node.getAttribute(key) || fallback || "";
    }
    // Choose the observer once when installing the module. Only an instrumented
    // window stores the values actually resolved by this layout pass.
    if (window.ZionDevTools && window.ZionDevTools.traceLayout) {
        attr = window.ZionDevTools.traceLayout(attr);
        box = window.ZionDevTools.traceBox(box);
        refresh = window.ZionDevTools.tracePass(refresh);
    }
    // Keep the declaration intact across resize. Only a trailing % is relative.
    function pixels(value, available) {
        if (!/^\d+(?:\.\d+)?(?:px|%)?$/.test(value)) throw Error("Invalid ZUI dimension " + value);
        var n = parseFloat(value);
        return /%$/.test(value) ? Math.round(Math.max(0, available) * n / 100) : n;
    }
    function edges(value) {
        var a = (value || "0").split(/\s+/).map(Number);
        return [a[0], a.length > 1 ? a[1] : a[0], a.length > 2 ? a[2] : a[0],
            a.length > 3 ? a[3] : (a.length > 1 ? a[1] : a[0])];
    }
    function px(n) { return Math.round(n) + "px"; }
    function box(node, x, y, w, h) {
        var inset = edges(attr(node,"inset","0")), s = node.style;
        s.position = "absolute";
        s.left = px(x + inset[3]);
        s.top = px(y + inset[0]);
        s.width = w == null ? "" : px(Math.max(0, w - inset[1] - inset[3]));
        s.height = h == null ? "" : px(Math.max(0, h - inset[0] - inset[2]));
    }
    function participants(host) {
        return Array.prototype.filter.call(host.children, function (node) {
            return !/^(LEGEND|SCRIPT|STYLE|LINK|META|TITLE)$/.test(node.tagName) && !node.hasAttribute("hidden") &&
                !node.hasAttribute("floating");
        });
    }
    // Do not measure inactive pages at zero width or reset their scrollbars.
    function shown(root, selector) {
        return Array.prototype.filter.call(root.querySelectorAll(selector),function (node) {
            for (var p=node; p && p!==root; p=p.parentNode) {
                if (p.hasAttribute("hidden")) return false;
            }
            return true;
        });
    }
    function announce(event, root) {
        ZUI.emit(event,root,function (selector) { return shown(root,selector); });
    }
    // A layout without a layout parent participates in normal document flow.
    // Size it against the containing block, not against unrelated siblings.
    function arrangeRoots(container) {
        // Fixed rows in normal flow are independent. Write their outer boxes
        // first, then read all client sizes before positioning any children.
        var rows = [];
        each.call(container.querySelectorAll("[axis],[layout-engine]"), function (layout) {
            for (var p = layout.parentNode; p !== container; p = p.parentNode) {
                if (p.hasAttribute("axis") || p.hasAttribute("layout-engine") || p.hasAttribute("hidden")) return;
            }
            if (layout.hasAttribute("hidden")) return;
            var style = layout.style, w = attr(layout,"width","fill"), h = attr(layout,"height","fill");
            style.position = "relative";
            style.width = !w || w === "fill" ? "100%" : w === "auto" || /%$/.test(w) ? w : px(pixels(w,0));
            style.height = !h || h === "fill" ? "100%" : h === "auto" || /%$/.test(h) ? h : px(pixels(h,0));
            if (attr(layout,"axis") === "horizontal" && /^\d+(?:px)?$/.test(h) &&
                    !layout.querySelector("[axis],[layout-engine],[width=auto],[intrinsic-width=auto]")) {
                rows.push(layout);
                return;
            }
            if (h === "auto") style.height = px(arrange(layout,true));
            else arrange(layout,false);
        });
        if (!rows.length) return;
        var sizes = rows.map(function (row) {
            return {width:row.clientWidth, height:row.clientHeight};
        });
        rows.forEach(function (row,i) { arrange(row,false,sizes[i]); });
    }
    function arrange(host, intrinsic, size) {
        var axis = attr(host,"axis"), engine = attr(host,"layout-engine");
        if (!axis && !engine) {
            arrangeRoots(host);
            announce("measure",host);
            return intrinsic ? host.offsetHeight : 0;
        }
        var nodes = participants(host), vertical = axis !== "horizontal";
        var p = edges(attr(host,"padding","0")), gap = Number(attr(host,"spacing","0"));
        var width = (size ? size.width : host.clientWidth) - p[1] - p[3];
        var height = (size ? size.height : host.clientHeight) - p[0] - p[2];
        var space = (vertical ? height : width) - gap * Math.max(0, nodes.length - 1);
        var maxHeight = 0;
        if (engine) {
            var adapter = Object.prototype.hasOwnProperty.call(ZUI,engine) && ZUI[engine];
            if (!adapter || typeof adapter.solve !== "function") throw Error("Missing layout engine: "+engine);
            adapter.solve(host);
            each.call(nodes, function (node) {
                var s = node.style;
                box(node, parseFloat(s.left), parseFloat(s.top), parseFloat(s.width),
                    intrinsic ? null : parseFloat(s.height) || host.clientHeight);
                maxHeight = Math.max(maxHeight, arrange(node, intrinsic));
            });
            if (intrinsic) each.call(nodes, function (node) {
                node.style.height = px(maxHeight);
                arrange(node, false);
            });
            return intrinsic ? maxHeight : host.offsetHeight;
        }
        // Measure natural tracks at the allocated width before sharing the remainder.
        var remaining = space, fills = 0;
        var tracks = nodes.map(function (node) {
            var value = attr(node,vertical ? "height" : "width","fill",
                node.getAttribute(vertical ? "intrinsic-height" : "intrinsic-width"));
            var n;
            if (value === "auto") {
                box(node,0,0,vertical && !attr(node,"align") ? width : null,null);
                n = vertical ? arrange(node,true) : node.offsetWidth;
            } else if (value === "fill") {
                fills++;
                return null;
            } else n = pixels(value,space);
            if (!isFinite(n)) throw Error("Invalid ZUI size " + value);
            remaining -= n;
            return n;
        });
        if (!intrinsic && !fills && remaining > 0 && nodes.length > 1 && attr(host,"distribute") === "between")
            gap += remaining / (nodes.length - 1);
        var at = 0;
        nodes.forEach(function (node, i) {
            var n = tracks[i], align = attr(node,"align");
            if (n === null) {
                n = Math.max(Number(attr(node,"minimum","0")), Math.round(remaining / fills--));
                remaining -= n;
            }
            if (vertical) {
                box(node,p[3],p[0]+at,align ? null : width,n);
                if (align === "end") node.style.left = px(p[3]+width-node.offsetWidth);
                arrange(node,false);
            } else {
                box(node,p[3]+at,p[0],n,intrinsic ? null : height);
                maxHeight = Math.max(maxHeight, arrange(node,intrinsic));
            }
            at += n + gap;
        });
        if (intrinsic && !vertical) nodes.forEach(function (node) {
            node.style.height = px(maxHeight);
            arrange(node,false);
        });
        return intrinsic ? (vertical ? at-gap+p[0]+p[2] : maxHeight+p[0]+p[2]) : 0;
    }
    function overflow(node) {
        var mode = attr(node,"scroll");
        if (mode === "vertical") {
            node.style.overflowX = "hidden";
            node.style.overflowY = "auto";
        } else node.style.overflow = mode;
    }
    // Coalesce content changes. An explicit layout in this turn satisfies the request.
    var pending = null;
    ZUI.on("requestLayout",function () {
        if (pending === null) pending = setTimeout(refresh,0);
    });
    function refresh() {
        if (pending !== null) { clearTimeout(pending); pending = null; }
        var root = document.querySelector("[layout-root]");
        // Ordinary containers use the CSS content box. Managed tracks handle their own padding.
        each.call(shown(root,"[padding]:not([axis]):not([layout-engine])"), function (node) {
            node.style.padding = edges(attr(node,"padding","0")).map(px).join(" ");
        });
        // Share natural label widths only among sibling rows. Remeasure for language and font changes.
        var groups = [], labels = shown(root,"[share]");
        labels.forEach(function (node) { node.style.width = ""; });
        labels.forEach(function (node) {
            var group = node.parentNode.parentNode;
            if (!group._zuiWidths) {
                groups.push(group);
                group._zuiWidths = {};
            }
            var key = attr(node,"share");
            group._zuiWidths[key] = Math.max(group._zuiWidths[key] || 0, node.offsetWidth);
        });
        labels.forEach(function (node) {
            node.style.width = px(node.parentNode.parentNode._zuiWidths[attr(node,"share")]);
        });
        groups.forEach(function (group) { delete group._zuiWidths; });
        var fillRows = [], measureRows = [];
        each.call(shown(root,"[flow]"), function (node) {
            var gap = Number(attr(node,"spacing","0"));
            var gaps = gap * Math.max(0, node.children.length-1), fixed = gaps, fills = [], relative = [], fixedItems = [];
            each.call(node.children, function (item, i) {
                item.style.marginRight = i+1 === node.children.length ? "0" : px(gap);
                item.style.marginBottom = px(Number(attr(node,"row-gap","0")));
                var size = attr(item,"width","fill");
                if (size === "fill") { item.style.width = "0px"; fills.push(item); return; }
                if (/%$/.test(size)) { relative.push(item); return; }
                if (size !== "auto") item.style.width = px(pixels(size,0));
                fixedItems.push(item);
            });
            if (!fills.length && !relative.length) return;
            measureRows.push(function () {
                fixedItems.forEach(function (item) { fixed += item.offsetWidth; });
            });
            fillRows.push(function () {
                relative.forEach(function (item) {
                    item.style.width = px(pixels(attr(item,"width"),node.clientWidth-gaps));
                    fixed += item.offsetWidth;
                });
                if (!fills.length) return;
                var width = Math.max(0, Math.floor((node.clientWidth - fixed)/fills.length));
                fills.forEach(function (item) { item.style.width = px(width); });
            });
        });
        measureRows.forEach(function (measure) { measure(); });
        each.call(shown(root,"[spacing]:not([axis]):not([flow]):not([layout-engine])"), function(node) {
            each.call(participants(node), function(c,i) { c.style.marginTop = i ? px(Number(attr(node,"spacing","0"))) : "0"; });
        });
        // Ignore obsolete scrollbars during measurement, then restore requested overflow.
        var scroll = shown(root,"[scroll]");
        each.call(scroll,function (node) { node.style.overflow = "hidden"; });
        arrange(root,false);
        each.call(scroll,function (node) {
            var width = node.clientWidth;
            overflow(node);
            if (node.clientWidth !== width) arrange(node,false);
        });
        announce("fit",root);
        announce("measure",root);
        fillRows.forEach(function (resize) { resize(); });
        announce("layout",root);
    }
    ZUI.layout = refresh;
    ZUI.pixels = pixels;
});
