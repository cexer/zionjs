ZUI.install(function (runtime) {
    "use strict";
    var clear=runtime.clear, part=runtime.part, resolve=ZUI.resolve;
    var popup = $("#menu")[0];
    function closeMenu() {
        runtime.emit("hideTip");
        if (!popup) return;
        popup.setAttribute("hidden","");
        clear(popup);
    }
    if (popup) {
        document.addEventListener("mousedown",function (event) {
            if (!popup.contains(event.target)) closeMenu();
        },false);
        window.addEventListener("blur",closeMenu,false);
    }
    function menu(owner, event, record, choose) {
        event.preventDefault();
        closeMenu();
        var source = part(owner,"menu"), separator = null;
        Array.prototype.slice.call(source.children).forEach(function (button) {
            if (button.tagName === "HR") { separator = button; return; }
            try {
                if (!resolve(button,"visible",record,!button.hasAttribute("hidden")) ||
                    resolve(button,"hidden",record,false)) return;
                var mark = button.lastElementChild;
                if (resolve(button,"checked",record,!mark.hasAttribute("hidden"))) mark.removeAttribute("hidden");
                else mark.setAttribute("hidden","");
                button.disabled = !!resolve(button,"disabled",record,button.disabled);
            } catch (error) {
                ZionJS.log("error",error.message,"menubox");
                return;
            }
            if (separator && popup.children.length) popup.appendChild(separator);
            separator = null;
            button.onclick = function () {
                if (button.disabled) return;
                var action = button.getAttribute("invoke");
                closeMenu();
                choose(action,record);
            };
            popup.appendChild(button);
        });
        if (!popup.children.length) return;
        popup.removeAttribute("hidden");
        positionMenu(popup,event);
    }
    function positionMenu(menu, event) {
        menu.style.left = Math.max(0, Math.min(event.clientX, window.innerWidth - menu.offsetWidth)) + "px";
        menu.style.top = Math.max(0, Math.min(event.clientY, window.innerHeight - menu.offsetHeight)) + "px";
    }
    ZUI.component("menubox", {
        mount:function () { return {close:closeMenu}; }
    });
    runtime.on("closeMenu",closeMenu);
    runtime.on("dismiss",closeMenu);
    $(document).on("zion-language",closeMenu);
    runtime.on("popup",function (request) {
        if (request.content) {
            popup.appendChild(request.content);
            popup.removeAttribute("hidden");
            positionMenu(popup,request.event);
        } else menu(request.owner,request.event,request.record,request.choose);
    });
});
