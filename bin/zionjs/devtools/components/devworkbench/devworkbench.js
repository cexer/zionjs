ZUI.install(function () {
    function t(key) { return ZT(key); }
    $("#workbench").on("click",".sourceLink",function (event) {
        event.preventDefault();
        var file=$(this).data("file");
        if (file) ZUI.emit("devsource",file);
    });
    // These views are read-only. Reuse the editor menu with the clicked block as its scope.
    $("#workbench").on("contextmenu",".selectable,.propertyTable",function (e) {
        if ($(e.target).is(".zui-editbox:not([aria-readonly]),.zui-tab,.zui-pushbutton:not(.sourceLink)")) return;
        e.preventDefault(); e.stopPropagation();
        var node=$(e.target).closest(".zui-editbox,.zui-static,.sourceLink,#model,#events,#console")[0] || this;
        var selection=window.getSelection();
        var selectedHere=!selection.isCollapsed && this.contains(selection.anchorNode) && this.contains(selection.focusNode);
        var menu=ZUI.templates("#editmenu").clone();
        ["copy","select-all"].forEach(function (key) {
            menu.find('[invoke="'+key+'"] [i18n]').removeAttr("i18n").text(t(key==="copy"?"copy":"all"));
        });
        function all() {
            var range=document.createRange();
            range.selectNodeContents(node);
            selection.removeAllRanges();
            selection.addRange(range);
        }
        ZUI.emit("popup",{template:menu,event:e,record:{readonly:true,selected:true},keepFocus:true,
            choose:function (action) {
                if (action==="select-all" || !selectedHere) all();
                if (action==="copy") document.execCommand("copy",false,null);
            }});
    });
});
