ZUI.install(function () {
    "use strict";
    var translateTree=ZUI.translate;
    function ZionJSMessageBox() {}
    // A single active session per document. Controllers survive repeated opens.
    var builtin = ZUI.templates("#zui-okcancelbox")[0];
    function finishBox(host, command) {
        if (!ZUI.messagebox.active || ZUI.messagebox.active.host !== host) return;
        var session = ZUI.messagebox.active;
        ZUI.messagebox.active = null;
        host.setAttribute("hidden","");
        ZUI.emit("dismiss");
        if (session.focus && document.body.contains(session.focus)) session.focus.focus();
        // No writes after the callback: it can open the next step immediately.
        if (session.callback) session.callback(command);
    }
    document.addEventListener("keydown",function (e) {
        if (!ZUI.messagebox.active) return;
        if (e.keyCode === 27) {
            e.preventDefault();
            e.stopPropagation();
            finishBox(ZUI.messagebox.active.host,"cancel");
        } else if (e.keyCode === 9) {
            var controls = ZUI.messagebox.active.host.querySelectorAll("button[invoke]:not([disabled])");
            if (!controls.length) return;
            var i = Array.prototype.indexOf.call(controls,document.activeElement);
            e.preventDefault();
            controls[(i + (e.shiftKey ? -1 : 1) + controls.length) % controls.length].focus();
        }
    },true);
    function messageBox(host) {
        if (!$(host).hasClass("zui-messagebox")) throw Error("Expected a messagebox");
        var box = host._zionBox;
        if (!box) {
            var content = host.querySelector(".zui-messagebox-body");
            var message = content.querySelector(".zui-messagebox-text"), buttons = host.querySelectorAll("button");
            if (!message) throw Error("Missing messagebox content");
            Array.prototype.forEach.call(buttons,function (button) {
                if (!button.getAttribute("invoke")) throw Error("Missing messagebox button command");
            });
            host.addEventListener("click",function (e) {
                for (var node=e.target;node && node!==host;node=node.parentNode) {
                    if (node.tagName==="BUTTON" && !node.disabled) {
                        finishBox(host,node.getAttribute("invoke"));
                        return;
                    }
                }
            },false);
            box = host._zionBox = new ZionJSMessageBox();
            box.dismiss = function () { finishBox(host,"dismiss"); };
            box.show = function (text,callback) {
                if (text && typeof text==="object") {
                    callback = text.callback;
                    text = text.text;
                }
                if (typeof text!=="string" || (callback!=null && typeof callback!=="function"))
                    throw Error("Expected message text and optional callback");
                var previous = ZUI.messagebox.active;
                if (previous) previous.host.setAttribute("hidden","");
                var focus = previous ? previous.focus : document.activeElement;
                if (host===builtin && !document.body.contains(host)) document.body.appendChild(host);
                ZUI.emit("dismiss");
                message.textContent = text;
                translateTree(host);
                ZUI.messagebox.active = {host:host,callback:callback,focus:focus};
                host.removeAttribute("hidden");
                var target = host.querySelector('button[invoke="cancel"]:not([disabled])') ||
                             host.querySelector('button:not([disabled])');
                if (target) target.focus();
                if (previous && previous.callback) previous.callback("dismiss");
                return box;
            };
        }
        return box;
    }
    ZUI.on("pageleave",function (old) {
        if (old && ZUI.messagebox.active) finishBox(ZUI.messagebox.active.host,"dismiss");
    });
    ZUI.component("messagebox", {
        defaultRoot:builtin,
        mount:messageBox
    });
    ZUI.messagebox.active = null;
});
