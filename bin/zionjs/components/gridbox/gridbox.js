ZUI.install(function () {
    "use strict";
    var notify=ZUI.notify, attachRows=ZUI.collection.attach;
    function columns(owner, saved, commit) {
        var table = owner.querySelector("table");
        var cols = table.querySelectorAll("col"), head = table.tHead;
        var cells = head.rows[0].cells, last = cells.length - 1;
        var values = String(saved || owner._zuiWidthsSaved || "").split(",").map(Number);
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
        if (owner.getAttribute("resizable") !== "true") return table.tBodies[0];
        head.onmousemove = function (e) {
            head.style.cursor = edge(e.clientX) < 0 ? "" : "col-resize";
        };
        head.onmousedown = function (e) {
            var index = edge(e.clientX);
            if (index < 0 || e.button !== 0 || ZUI.gridbox.dragOwner) return;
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
                owner._cancelColumnDrag = null;
                ZUI.gridbox.dragOwner = null;
                ZUI.emit("dragend",owner);
                head.style.cursor = "";
                if (!cancelled && current) {
                    values = current;
                    owner._zuiWidthsSaved = values.join(",");
                    if (commit) commit(owner.getAttribute("widths"),owner._zuiWidthsSaved);
                    notify(owner,"columnresize",owner._zuiWidthsSaved);
                }
                paint(values);
            }
            function cancel() { finish(true); }
            function key(ev) { if (ev.keyCode === 27) cancel(); }
            function up(ev) { if (ev.button === 0) { move(ev); finish(false); } }
            ZUI.gridbox.dragOwner = owner;
            owner._cancelColumnDrag = cancel;
            document.addEventListener("mousemove",move,true);
            document.addEventListener("mouseup",up,true);
            document.addEventListener("keydown",key,true);
            window.addEventListener("blur",cancel,true);
            ZUI.emit("dragstart",owner);
        };
        return table.tBodies[0];
    }
    ZUI.component("gridbox", {
        mount:function (owner) {
            var body = columns(owner);
            var collection = attachRows(owner,body,"row");
            function cancel() { if (owner._cancelColumnDrag) owner._cancelColumnDrag(); }
            function fit() { if (!owner._zuiDragging) owner._zuiFit(); }
            function rows(records,options) {
                options = options || {};
                cancel();
                columns(owner,options.widths,options.onColumnResize);
                if (options.tone) {
                    var tone=options.tone, decorate=options.decorate;
                    options=$.extend({},options,{decorate:function (row,record) {
                        var value=tone(record);
                        if (value) row.setAttribute("tone",value);
                        if (decorate) decorate(row,record);
                    }});
                }
                collection.rows(records,options);
                if (!records.length) {
                    var empty = ZUI.clone(owner,"empty");
                    empty.cells[0].colSpan = body.parentNode.tHead.rows[0].cells.length;
                    body.appendChild(empty);
                }
                fit();
            }
            this.dispose = function () {
                cancel();
                collection.dispose();
                var head = body.parentNode.tHead;
                head.onmousemove = head.onmousedown = owner._zuiFit = null;
            };
            return {
                rows:rows, fit:fit,
                widths:function () {
                    return $(body.parentNode.tHead.rows[0].cells).map(function () { return this.offsetWidth; }).get();
                }
            };
        },
        unmount:function () { this.dispose(); }
    });
    ZUI.gridbox.dragOwner = null;
    ZUI.gridbox.cancelDrag = function () {
        if (ZUI.gridbox.dragOwner) ZUI.gridbox.dragOwner._cancelColumnDrag();
    };
    ZUI.on("dismiss",ZUI.gridbox.cancelDrag);
    ZUI.on("fit",function(root, shown){
        shown(".zui-gridbox").forEach(function(grid){
            if(grid._zuiFit && !grid._zuiDragging) grid._zuiFit();
        });
    });
});
