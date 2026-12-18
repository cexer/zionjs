ZUI.install(function (runtime) {
    "use strict";
    var part=runtime.part;
    function closeMenu() { runtime.emit("closeMenu"); }
    function editor(node) {
        if (!node || node.disabled) return false;
        return node.tagName === "TEXTAREA" || (node.tagName === "PRE" && node.hasAttribute("mode")) ||
            (node.tagName === "INPUT" && /^(text|search|password|tel|url)$/.test(node.type));
    }
    function selectText(node) {
        if (node.tagName !== "PRE") { node.select(); return; }
        var range = document.createRange(), selection = window.getSelection();
        range.selectNodeContents(node);
        selection.removeAllRanges();
        selection.addRange(range);
    }
    function hasSelection(node) {
        if (node.tagName !== "PRE") return node.selectionStart !== node.selectionEnd;
        var selection = window.getSelection();
        return !selection.isCollapsed && node.contains(selection.anchorNode) && node.contains(selection.focusNode);
    }
    document.addEventListener("keydown",function (event) {
        if (!editor(event.target)) return;
        closeMenu();
        // WKE handles Ctrl+C/X/V. Scope Select All to this box, including read-only text.
        if (event.ctrlKey && !event.altKey && !event.shiftKey && event.keyCode === 65) {
            event.preventDefault();
            selectText(event.target);
        }
    },false);
    document.addEventListener("contextmenu",function (event) {
        var node = event.target;
        if (!editor(node)) return;
        event.preventDefault();
        closeMenu();
        if (document.activeElement !== node) node.focus();
        var selected = hasSelection(node), readonly = node.readOnly || node.tagName === "PRE";
        var source = part(document.body,"edit-menu"), popup = document.createDocumentFragment();
        Array.prototype.slice.call(source.children).forEach(function (button) {
            var command = button.getAttribute("invoke");
            if (!command) { popup.appendChild(button); return; }
            if (readonly && (command === "paste" || command === "cut")) return;
            var text = {"cut":"Cut","copy":"Copy","paste":"Paste","select-all":"Select all"};
            var token = "edit." + command;
            button.appendChild(document.createTextNode(ZT(token,text[command])));
            button.disabled = !selected && (command === "copy" || command === "cut");
            button.onmousedown = function (e) { e.preventDefault(); };
            button.onclick = function () {
                closeMenu();
                if (document.activeElement !== node || node.disabled) return;
                if (command === "select-all") selectText(node);
                else if (command === "paste" && !node.readOnly) {
                    if (!document.execCommand("paste",false,null) && window.wkeCallNative)
                        ZionJS.call("editorPaste",{});
                } else if (hasSelection(node)) document.execCommand(command,false,null);
            };
            popup.appendChild(button);
        });
        runtime.emit("popup",{content:popup,event:event});
    },false);
});
