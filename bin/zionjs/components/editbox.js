ZUI.install(function () {
    "use strict";
    function closeMenu() { $menubox("#menu").close(); }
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
        ZUI.emit("popup",{
            template:ZUI.templates("#edit-menu"),
            event:event,
            record:{selected:hasSelection(node), readonly:!!node.readOnly || node.tagName === "PRE"},
            keepFocus:true,
            choose:function (command) {
                if (document.activeElement !== node || node.disabled) return;
                if (command === "select-all") selectText(node);
                else if (command === "paste" && !node.readOnly) {
                    if (!document.execCommand("paste",false,null) && window.wkeCallNative)
                        ZionJS.call("editorPaste",{});
                } else if (hasSelection(node)) document.execCommand(command,false,null);
            }
        });
    },false);
});
