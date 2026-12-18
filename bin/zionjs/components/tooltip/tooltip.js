ZUI.install(function () {
    "use strict";
    var shared = ZUI.tooltip = {dragging:false, timer:null, point:null};
    ZUI.on("dragstart",function () { shared.dragging=true; });
    ZUI.on("dragend",function () { shared.dragging=false; });
    // The off-screen WKE paint path does not display the browser's title popup.
    // Resolve text at hover time, including labels and newly cloned rows.
    var tip = $('[role="tooltip"]')[0];
    function hideTip() {
        clearTimeout(shared.timer);
        shared.point = null;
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
        if (!shared.point || !document.body.contains(shared.point.node) ||
            document.elementFromPoint(shared.point.x, shared.point.y) !== shared.point.node) return hideTip();
        var text = tipFor(shared.point.node);
        if (!text) return hideTip();
        tip.textContent = text;
        tip.removeAttribute("hidden");
        var x = Math.min(shared.point.x+10,window.innerWidth-tip.offsetWidth-4);
        var y = shared.point.y+19;
        if (y+tip.offsetHeight > window.innerHeight-4) y = shared.point.y-tip.offsetHeight-5;
        tip.style.left = Math.max(4,x)+"px";
        tip.style.top = Math.max(4,y)+"px";
    }
    if (tip && typeof window.wkeCallNative === "function") {
        document.addEventListener("mousemove",function (e) {
            if (shared.point && shared.point.node === e.target && Math.abs(shared.point.x-e.clientX) < 4 &&
                Math.abs(shared.point.y-e.clientY) < 4) return;
            hideTip();
            if (e.buttons || shared.dragging) return;
            shared.point = {node:e.target,x:e.clientX,y:e.clientY};
            shared.timer = setTimeout(revealTip,450);
        },true);
        ["mousedown","mouseout","keydown","scroll","mousewheel"].forEach(function (event) {
            document.addEventListener(event,hideTip,true);
        });
        window.addEventListener("blur",hideTip,false);
        window.addEventListener("resize",hideTip,false);
    }
    ZUI.on("dismiss",hideTip);
    ZUI.on("hideTip",hideTip);
    ZUI.on("beforeRows",function(owner){ if(shared.point && owner.contains(shared.point.node)) hideTip(); });
});
