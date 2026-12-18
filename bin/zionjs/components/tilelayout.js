ZUI.install(function (runtime) {
    "use strict";
    var each=Array.prototype.forEach;
    function px(value) { return Math.round(value)+"px"; }
    function attr(node,key) { return node.getAttribute(key) || ""; }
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
    runtime.on("measure",function(scope) {
        runtime.shown(scope,".zui-tilelayout").forEach(tiles);
    });
});
