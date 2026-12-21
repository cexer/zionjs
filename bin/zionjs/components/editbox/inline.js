ZUI.component("editbox", {
    mount:function (dom) {
        var state=this, editor=$(dom);
        function finish(text) {
            var session=state.session;
            if (!session) return;
            state.session=null;
            editor.off(".zioninline").detach().removeClass("zui-inline-editor");
            if (session.anchor.parentNode) session.anchor.parentNode.replaceChild(dom,session.anchor);
            var cell=session.cell;
            delete cell[0]._zuiFieldLocked;
            cell.removeClass("zui-inline-cell");
            if (text===undefined) cell.append(session.content);
            else cell.text(text);
        }
        function inline(target,value) {
            var cell=$(target);
            if (cell.length!==1 || cell[0].nodeType!==1 || cell[0]._zuiFieldLocked ||
                    cell[0]===dom || cell[0].contains(dom) || dom.contains(cell[0]) ||
                    dom.tagName!=="INPUT" || dom.readOnly || dom.disabled)
                throw Error("Expected a cell and a writable single-line editbox");
            finish();
            var anchor=document.createComment("editbox");
            dom.parentNode.insertBefore(anchor,dom);
            state.session={anchor:anchor,cell:cell,content:cell.contents().detach()};
            cell[0]._zuiFieldLocked=true;
            cell.addClass("zui-inline-cell");
            editor.detach().appendTo(cell).addClass("zui-inline-editor")
                .val(value==null ? "" : value).on("keydown.zioninline",function (event) {
                    if (event.which!==13 && event.which!==27) return;
                    event.preventDefault();
                    event.stopPropagation();
                    ZUI.notify(dom,event.which===13 ? "accept" : "cancel",dom.value);
                });
            editor.on("blur.zioninline",function () {
                var session=state.session;
                if (!session) return;
                ZUI.notify(dom,"editblur",dom.value);
                if (state.session===session) finish();
            });
            editor.focus().select();
        }
        state.finish=finish;
        return {inline:inline,finish:finish};
    },
    unmount:function () { this.finish(); }
});
