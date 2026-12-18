// WKE ES5 layout. Track sizes belong to the direct parent, not to page ids.
(function () {
    "use strict";
    var each = Array.prototype.forEach;
    function attr(node, key) {
        return node.getAttribute(key) || "";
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
        var inset = edges(attr(node,"inset")), s = node.style;
        s.position = "absolute";
        s.left = px(x + inset[3]);
        s.top = px(y + inset[0]);
        s.width = w == null ? "" : px(Math.max(0, w - inset[1] - inset[3]));
        s.height = h == null ? "" : px(Math.max(0, h - inset[0] - inset[2]));
    }
    function participants(host) {
        return Array.prototype.filter.call(host.children, function (node) {
            return !/^(LEGEND|SCRIPT|STYLE|LINK|META|TITLE)$/.test(node.tagName) && !node.hasAttribute("hidden") &&
                node.getAttribute("role") !== "dialog" && node.getAttribute("role") !== "menu";
        });
    }
    // Use the content width after sizing the parent. Native WKE scrollbars
    // reduce clientWidth, so check again after vertical overflow settles.
    function tiles(node) {
        var width = node.clientWidth;
        if (!width) return;
        var gap = Number(attr(node,"column-gap")), rowGap = Number(attr(node,"row-gap"));
        var minimum = Number(attr(node,"column-width"));
        var columns = minimum > 0 ? Math.floor((width + gap) / (minimum + gap)) : Number(attr(node,"columns"));
        columns = Math.max(1, Math.floor(columns) || 1);
        var space = width - (columns-1)*gap;
        each.call(node.children, function (item,i) {
            var col = i % columns;
            var w = Math.floor((col+1)*space/columns) - Math.floor(col*space/columns);
            item.style.width = px(w);
            item.style.marginRight = col === columns-1 ? "0" : px(gap);
            item.style.marginTop = i < columns ? "0" : px(rowGap);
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
    function sizeTiles(host) {
        each.call(shown(host,".zui-tilelayout"), tiles);
    }
    // A layout without a layout parent participates in normal document flow.
    // Size it against the containing block, not against unrelated siblings.
    function arrangeRoots(container) {
        each.call(container.querySelectorAll("[axis],[vfl]"), function (layout) {
            for (var p = layout.parentNode; p !== container; p = p.parentNode) {
                if (p.hasAttribute("axis") || p.hasAttribute("vfl") || p.hasAttribute("hidden")) return;
            }
            if (layout.hasAttribute("hidden")) return;
            var style = layout.style, w = attr(layout,"width"), h = attr(layout,"height");
            style.position = "relative";
            style.width = !w || w === "fill" ? "100%" : w === "auto" || /%$/.test(w) ? w : px(pixels(w,0));
            style.height = !h || h === "fill" ? "100%" : h === "auto" || /%$/.test(h) ? h : px(pixels(h,0));
            if (h === "auto") style.height = px(arrange(layout,true));
            else arrange(layout,false);
        });
    }
    function arrange(host, intrinsic) {
        var axis = attr(host,"axis"), vfl = host.hasAttribute("vfl");
        if (!axis && !vfl) {
            arrangeRoots(host);
            sizeTiles(host);
            return host.offsetHeight;
        }
        var nodes = participants(host), vertical = axis !== "horizontal";
        var p = edges(attr(host,"padding")), gap = Number(attr(host,"spacing"));
        var width = host.clientWidth - p[1] - p[3], height = host.clientHeight - p[0] - p[2];
        var space = (vertical ? height : width) - gap * Math.max(0, nodes.length - 1);
        var maxHeight = 0;
        if (vfl) {
            if (!ZionJS._auto) throw Error("Missing zui-autolayout.js");
            ZionJS._auto.solve(host);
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
            var value = (!vertical && node.getAttribute("intrinsic-width")) || attr(node,vertical ? "height" : "width") || "fill";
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
                n = Math.max(Number(attr(node,"minimum")), Math.round(remaining / fills--));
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
        return intrinsic ? (vertical ? at-gap+p[0]+p[2] : maxHeight+p[0]+p[2]) : host.offsetHeight;
    }
    function overflow(node) {
        var mode = attr(node,"scroll");
        if (mode === "vertical") {
            node.style.overflowX = "hidden";
            node.style.overflowY = "auto";
        } else node.style.overflow = mode;
    }
    function refresh() {
        var root = document.querySelector(".zui-window");
        // Ordinary containers use the CSS content box. Managed tracks handle their own padding.
        each.call(shown(root,"[padding]:not([axis]):not([vfl])"), function (node) {
            node.style.padding = edges(attr(node,"padding")).map(px).join(" ");
        });
        // Share natural label widths only among sibling rows. Remeasure for language and font changes.
        var groups = [];
        each.call(shown(root,"[share]"), function (node) {
            var group = node.parentNode.parentNode;
            if (!group._zuiWidths) {
                groups.push(group);
                group._zuiWidths = {};
            }
            var key = attr(node,"share");
            node.style.width = "";
            group._zuiWidths[key] = Math.max(group._zuiWidths[key] || 0, node.offsetWidth);
        });
        each.call(shown(root,"[share]"), function (node) {
            node.style.width = px(node.parentNode.parentNode._zuiWidths[attr(node,"share")]);
        });
        groups.forEach(function (group) { delete group._zuiWidths; });
        var fillRows = [];
        each.call(shown(root,"[flow]"), function (node) {
            var gap = Number(attr(node,"spacing"));
            var gaps = gap * Math.max(0, node.children.length-1), fixed = gaps, fills = [], relative = [];
            each.call(node.children, function (item, i) {
                item.style.marginRight = i+1 === node.children.length ? "0" : px(gap);
                item.style.marginBottom = px(Number(attr(node,"row-gap")));
                var size = attr(item,"width") || "fill";
                if (size === "fill") { item.style.width = "0px"; fills.push(item); return; }
                if (/%$/.test(size)) { relative.push(item); return; }
                if (size !== "auto") item.style.width = px(pixels(size,0));
                fixed += item.offsetWidth;
            });
            if (fills.length || relative.length) fillRows.push(function () {
                relative.forEach(function (item) {
                    item.style.width = px(pixels(attr(item,"width"),node.clientWidth-gaps));
                    fixed += item.offsetWidth;
                });
                if (!fills.length) return;
                var width = Math.max(0, Math.floor((node.clientWidth - fixed)/fills.length));
                fills.forEach(function (item) { item.style.width = px(width); });
            });
        });
        each.call(shown(root,"[spacing]:not([axis]):not([flow]):not([vfl])"), function(node) {
            each.call(participants(node), function(c,i) { c.style.marginTop = i ? px(Number(attr(node,"spacing"))) : "0"; });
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
        each.call(shown(root,".zui-gridbox"),function (grid) {
            if (grid._zuiFit && !grid._zuiDragging) grid._zuiFit();
        });
        sizeTiles(root);
        fillRows.forEach(function (resize) { resize(); });
        each.call(shown(root,".zui-tablayout"),function (host) {
            if (!host._zuiRestore) return;
            host.scrollLeft = host._zuiRestore[0];
            host.scrollTop = host._zuiRestore[1];
            host._zuiRestore = null;
        });
        var title = root.querySelector(".zui-titlebar, .zui-dragstrip"), controls = root.querySelector(".zui-controls");
        if (ZionJS.call) {
            ZionJS.call("window.frame",[title ? Math.round(title.getBoundingClientRect().bottom) : 0,
                controls ? Math.round(controls.getBoundingClientRect().left) : window.innerWidth,
                parseInt(getComputedStyle(document.body, null).borderTopLeftRadius, 10) || 0]);
        }
    }
    ZUI.layout = refresh;
    ZUI.pixels = pixels;
}());
