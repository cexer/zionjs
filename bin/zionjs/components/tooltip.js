ZUI.install(function (runtime) {
    "use strict";
    var dragging = false;
    runtime.on("dragstart",function () { dragging=true; });
    runtime.on("dragend",function () { dragging=false; });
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
            if (e.buttons || dragging) return;
            point = {node:e.target,x:e.clientX,y:e.clientY};
            tipTimer = setTimeout(revealTip,450);
        },true);
        ["mousedown","mouseout","keydown","scroll","mousewheel"].forEach(function (event) {
            document.addEventListener(event,hideTip,true);
        });
        window.addEventListener("blur",hideTip,false);
        window.addEventListener("resize",hideTip,false);
    }
    runtime.on("dismiss",hideTip);
    runtime.on("hideTip",hideTip);
    runtime.on("beforeRows",function(owner){ if(point && owner.contains(point.node)) hideTip(); });
});
