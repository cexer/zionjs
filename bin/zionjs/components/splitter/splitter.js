ZUI.install(function () {
    "use strict";
    var notify=ZUI.notify;
    function bindSplitter(handle, pane, initial, save, axis, coordinate, shared) {
        var low = Number(handle.getAttribute("min-"+axis));
        var high = Number(handle.getAttribute("max-"+axis));
        var size = Number(initial);
        if (!isFinite(low) || !isFinite(high) || low < 0 || high < low)
            throw Error("Invalid splitter limits for "+axis);
        if (initial == null || !isFinite(size) || size < low || size > high)
            size = Number(handle.getAttribute("initial-"+axis));
        if (!isFinite(size)) throw Error("Invalid initial "+axis);
        if (handle._releaseSplit) handle._releaseSplit();
        handle.setAttribute("aria-valuemin", low);
        handle.setAttribute("aria-valuemax", high);
        function apply(value, layout) {
            size = Math.min(high, Math.max(low, value));
            pane.setAttribute("intrinsic-"+axis, size);
            handle.setAttribute("aria-valuenow", size);
            if (layout && handle.offsetWidth && handle.offsetHeight) ZUI.layout();
        }
        var release = null;
        handle.onmousedown = function (event) {
            if (event.button !== 0 || shared.dragOwner) return;
            event.preventDefault();
            var start = event[coordinate], original = size;
            // Commit the first move immediately. Coalesce a burst of pointer
            // messages and flush the last position before firing change.
            var lastLayout = 0, timer = null;
            function paintSize() {
                timer = null;
                lastLayout = Date.now();
                ZUI.layout();
            }
            function move(e) {
                var next = Math.min(high, Math.max(low, original + e[coordinate] - start));
                if (next === size) return;
                apply(next,false);
                if (timer !== null) return;
                var delay = 16 - (Date.now() - lastLayout);
                if (delay > 0) timer = setTimeout(paintSize,delay);
                else paintSize();
            }
            function finish() {
                document.removeEventListener("mousemove", move, true);
                document.removeEventListener("mouseup", finish, true);
                window.removeEventListener("blur", finish, true);
                shared.dragOwner = null;
                release = null;
                handle._finishDrag = null;
                if (timer !== null) {
                    clearTimeout(timer);
                    paintSize();
                }
                ZUI.emit("dragend",handle);
                if (size !== original) {
                    if (save) save(size);
                    notify(handle,"change",size);
                }
            }
            shared.dragOwner = handle;
            handle._finishDrag = release = finish;
            document.addEventListener("mousemove", move, true);
            document.addEventListener("mouseup", finish, true);
            window.addEventListener("blur", finish, true);
            ZUI.emit("dragstart",handle);
        };
        function dispose() {
            if (handle._releaseSplit !== dispose) return;
            handle.onmousedown = handle._releaseSplit = null;
            if (release) release();
        }
        Object.defineProperty(handle,"value",{
            configurable:true,
            get:function () { return size; },
            set:function (v) { if (isFinite(v)) apply(Number(v),true); }
        });
        handle._releaseSplit = dispose;
        apply(size,!!save);
        return dispose;
    }
    function register(name, axis, coordinate) {
        ZUI.on("pageleave",function () {
            if (ZUI[name].dragOwner) ZUI[name].dragOwner._finishDrag();
        });
        ZUI.component(name, {
            mount:function (dom) {
                function bind(pane, initial, save) {
                    if (pane && pane.jquery && pane.length === 1) pane = pane[0];
                    if (!pane || pane.nodeType !== 1) throw Error("Expected one pane element");
                    return bindSplitter(dom,pane,initial,save,axis,coordinate,ZUI[name]);
                }
                bind($(dom).prev());
                return {
                    bind:bind,
                    value:function (v) {
                        if (arguments.length) dom.value = v;
                        return dom.value;
                    }
                };
            },
            unmount:function (dom) { if (dom._releaseSplit) dom._releaseSplit(); }
        });
        ZUI[name].dragOwner = null;
    }
    register("hsplitter","width","clientX");
    register("vsplitter","height","clientY");
});
