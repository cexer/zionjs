ZUI.install(function () {
    "use strict";
    var resolve=ZUI.resolve;
    var popup = ZUI.templates("#menu").appendTo(document.body)[0];
    function closeMenu() {
        ZUI.emit("hideTip");
        if (!popup) return;
        popup.setAttribute("hidden","");
        $(popup).empty();
    }
    if (popup) {
        document.addEventListener("mousedown",function (event) {
            if (!popup.contains(event.target)) closeMenu();
        },false);
        window.addEventListener("blur",closeMenu,false);
    }
    function menu(request) {
        var event=request.event, record=request.record, choose=request.choose;
        event.preventDefault();
        closeMenu();
        var separator = null;
        var source = request.template ? request.template.clone()[0] : ZUI.clone(request.owner,"menu");
        if (request.template) {
            $(source).find("[i18n]").each(function () {
                $(this).text(ZT($(this).attr("i18n"),$(this).text()));
            });
        }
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
            if (request.keepFocus) button.onmousedown = function (e) { e.preventDefault(); };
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
    ZUI.on("dismiss",closeMenu);
    $(document).on("zion-language",closeMenu);
    ZUI.on("popup",menu);
});
