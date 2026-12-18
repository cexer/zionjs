// Direct children belong to this layout only. No global id lookup.
Object.defineProperty(ZionJS,"_auto",{value:(function (solver) {
    "use strict";
    var builds = 0, passes = 0, totalMs = 0;
    function now() { return window.performance && performance.now ? performance.now() : Date.now(); }
    function solve(host) {
        var start = now();
        if (!solver || !solver.VisualFormat || !solver.View) throw Error("Missing AutoLayout solver");
        var source = host.getAttribute("vfl");
        var entry = host._zuiConstraints;
        if (!entry || entry.source !== source) {
            var lines = source.split(/;|\r?\n/).map(function (line) {return line.trim();}).filter(Boolean);
            if (!lines.length) throw Error("Missing AutoLayout constraints");
            var constraints = solver.VisualFormat.parse(lines, {extended:true});
            if (!constraints.length) throw Error("Empty AutoLayout constraints");
            entry = {source:source, view:new solver.View({constraints:constraints})};
            host._zuiConstraints = entry;
            builds++;
        }
        var view = entry.view, names = {};
        var width = host.clientWidth, height = host.clientHeight;
        view.setSize(width, height);
        for (var j = 0; j < host.children.length; j++) {
            var item = host.children[j], intrinsic = item.getAttribute("intrinsic-width");
            var key = item.getAttribute("name"), declaredWidth = item.getAttribute("width") || "";
            if (!key || names[key]) throw Error("Missing or duplicate zui-autolayout name: " + key);
            names[key] = true;
            var child = view.subViews[key];
            if (!child) throw Error("Missing AutoLayout constraint");
            if (intrinsic) child.intrinsicWidth = Number(intrinsic);
            else if (declaredWidth && declaredWidth !== "fill" && declaredWidth !== "auto")
                child.intrinsicWidth = ZUI.pixels(declaredWidth,width);
            var declaredHeight = item.getAttribute("intrinsic-height") || item.getAttribute("height");
            if (declaredHeight && declaredHeight !== "fill" && declaredHeight !== "auto")
                child.intrinsicHeight = ZUI.pixels(declaredHeight,height);
            if (declaredHeight === "auto") {
                if (item.getAttribute("align")==="start") {
                    item.style.width = "auto";
                    child.intrinsicWidth = item.offsetWidth;
                } else if (child.width > 0) item.style.width = Math.round(child.width)+"px";
                item.style.height = "";
                child.intrinsicHeight = item.offsetHeight;
            }
        }
        for (var i = 0; i < host.children.length; i++) {
            var node = host.children[i], name = node.getAttribute("name");
            var box = view.subViews[name], style = node.style;
            style.position = "absolute";
            style.left = Math.round(box.left) + "px";
            style.top = Math.round(box.top) + "px";
            style.right = style.bottom = "auto";
            style.width = Math.max(0, Math.round(box.left + box.width) - Math.round(box.left)) + "px";
            style.height = box.height > 0 ? Math.round(box.height) + "px" : "auto";
        }
        passes++;
        totalMs += now()-start;
    }
    return {solve:solve, stats:function(){return {builds:builds,passes:passes,totalMs:totalMs};}};
}(ZionJS._solver))});
delete ZionJS._solver;

ZUI.install(function (runtime) {
    runtime.engines.constraints = ZionJS._auto.solve;
});
