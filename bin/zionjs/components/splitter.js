ZUI.install(function (runtime) {
    "use strict";
    var notify=runtime.notify;
    var endDrag;
    runtime.on("pageleave",function(){if(endDrag) endDrag();});
    function bindSplitter(handle, pane, initial, save, axis, coordinate) {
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
            if (event.button !== 0 || release) return;
            event.preventDefault();
            var start = event[coordinate], original = size;
            function move(e) {
                var next = Math.min(high, Math.max(low, original + e[coordinate] - start));
                if (next !== size) apply(next,true);
            }
            function finish() {
                document.removeEventListener("mousemove", move, true);
                document.removeEventListener("mouseup", finish, true);
                window.removeEventListener("blur", finish, true);
                endDrag = release = null;
                runtime.emit("dragend",handle);
                if (size !== original) {
                    if (save) save(size);
                    notify(handle,"change",size);
                }
            }
            endDrag = release = finish;
            runtime.emit("dragstart",handle);
            document.addEventListener("mousemove", move, true);
            document.addEventListener("mouseup", finish, true);
            window.addEventListener("blur", finish, true);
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
        ZUI.component(name, {
            mount:function (dom) {
                function bind(pane, initial, save) {
                    return bindSplitter(dom,runtime.element(pane),initial,save,axis,coordinate);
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
    }
    register("hsplitter","width","clientX");
    register("vsplitter","height","clientY");
});
