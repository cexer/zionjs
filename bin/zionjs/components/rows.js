ZUI.install(function () {
    "use strict";
    var notify=ZUI.notify;
    function mountCollection(node,body,key) {
        if (node._zuiParts && node._zuiParts.menu) {
            $(node).on("showmenu.zionrows",function (event,anchor) {
                var row = $(body).children(".selected").first()[0] || body.firstElementChild;
                if (!row || !row.oncontextmenu) return;
                var r = (anchor || row).getBoundingClientRect();
                $(row).trigger($.Event("contextmenu",{clientX:r.left,clientY:r.bottom}));
            });
        }
        var items = $(body).children().get();
        if (key==="item" && items.length) {
            // A single field-bearing item supplies the dynamic row prototype.
            node._zuiParts = node._zuiParts || Object.create(null);
            node._zuiParts.item = items[0].cloneNode(true);
            if (items.length===1 && items[0].querySelector("[field]")) {
                $(node).empty();
                return;
            }
        }
        items.forEach(function (row) {
            bindRow(node,body,row,undefined,{});
        });
    }
    function editField(row, field, options) {
        var key=field.getAttribute("field"), item=row._zuiRecord;
        if (!item || options.editable!==key) return;
        var cell=field;
        if (field.tagName==="BUTTON") {
            if (field.parentNode.children.length!==1) return;
            cell=field.parentNode;
        }
        var input=$(options.editor), api=input.editbox, previous=item[key];
        if (input.hasClass("zui-inline-editor")) input.blur();
        function finish(event) {
            var value=input.val();
            input.off(".zionrowedit");
            delete row._zuiEndEdit;
            api.finish();
            if (!event || event.type==="cancel" || !value.trim() || value===previous) return;
            item[key]=value;
            (field.querySelector("span") || field).textContent=value;
            field.title=value;
            if (options.onEdit) options.onEdit(item,key,previous);
        }
        row._zuiEndEdit=finish;
        input.on("accept.zionrowedit cancel.zionrowedit editblur.zionrowedit",finish);
        api.inline(cell,previous);
    }
    function bindRow(owner,body,row,record,options) {
        row._zuiRecord=record;
        var selectable=options.selectable!==false;
        function select() {
            $(body.children).removeClass("selected");
            $(row).addClass("selected");
        }
        function command(action,item,checked) {
            if (selectable) select();
            if (options.command) options.command(action,item,checked);
            else notify(owner,"command",{action:action,record:item,checked:checked});
        }
        $(row).on("command.zionrows",function (event,detail) {
            if (!detail) return;
            event.stopPropagation();
            command(detail.action,row._zuiRecord,detail.checked);
        });
        if (selectable) $(row).on("click.zionrows",select);
        if (options.editor && options.editable) $(row).on("dblclick.zionrows","[field]",function (event) {
            if ($(event.target).closest("input,textarea,select,a,[contenteditable]").length) return;
            editField(row,this,options);
        });
        if (owner._zuiParts && owner._zuiParts.menu) row.oncontextmenu=function (event) {
            if (selectable) select();
            ZUI.emit("popup",{owner:owner,event:event,record:row._zuiRecord,choose:options.choose || command});
        };
        if (options.selected && options.selected(record)) select();
    }
    function fill(row,record) {
        var fields = row.querySelectorAll("[field]");
        Array.prototype.forEach.call(fields,function (node) {
            if (node._zuiFieldLocked) return;
            var value = record[node.getAttribute("field")];
            var checkbox = node.querySelector("input[type=checkbox]");
            if (checkbox) checkbox.checked = !!value;
            else {
                var text = value == null ? "" : String(value);
                (node.querySelector("span") || node).textContent = text;
                node.title = text;
            }
        });
        Array.prototype.forEach.call(row.querySelectorAll("[image]"),function (img) {
            var src = record[img.getAttribute("image")];
            if (/^data:image\//.test(src)) { img.src = src; img.removeAttribute("hidden"); }
            else { img.removeAttribute("src"); img.setAttribute("hidden",""); }
        });
    }
    function render(owner, body, key, records, options, append) {
        if (append && !records.length) return;
        if (!append) {
            ZUI.emit("beforeRows",owner);
            $(body).children().each(function () {
                if (this._zuiEndEdit) this._zuiEndEdit();
                ZUI.unmount(this);
            });
            $(body).empty();
        }
        records.forEach(function (record) {
            var row = ZUI.clone(owner,key);
            fill(row,record);
            ZUI.mount(row);
            bindRow(owner,body,row,record,options);
            body.appendChild(row);
            if (options.decorate) options.decorate(row, record);
        });
        if (append && options.limit>0) {
            while (body.children.length>options.limit) {
                var oldest=body.firstElementChild;
                if (oldest._zuiEndEdit) oldest._zuiEndEdit();
                ZUI.unmount(oldest);
                $(oldest).remove();
            }
        }
        if ((append ? owner._zuiParts[key] : body).querySelector("[axis],[layout-engine]")) ZUI.emit("requestLayout");
        if (!append) $(body).children(".selected").each(function () {
            this.scrollIntoView(false);
        });
    }
    function attach(owner, body, key) {
        mountCollection(owner,body,key);
        // WKE can extend a double-click on nonselectable cells into adjacent text.
        $(body).on("mousedown.zionrows selectstart.zionrows",function (event) {
            if (event.which>1 || $(event.target).closest("input,textarea,select,button,a,pre,[contenteditable]").length) return;
            if (getComputedStyle(event.target).webkitUserSelect==="text") return;
            event.preventDefault();
            if (event.type==="mousedown" && $(document.activeElement).hasClass("zui-inline-editor"))
                document.activeElement.blur();
        });
        return {
            rows:function (records,options) { render(owner,body,key,records,options || {}); },
            append:function (records,options) { render(owner,body,key,records,options || {},true); },
            update:function (index,record,decorate) {
                var row=body.children[index];
                if (!row) throw Error("Missing row at "+index);
                if (row._zuiEndEdit) row._zuiEndEdit();
                row._zuiRecord=record;
                fill(row,record);
                if (decorate) decorate(row,record);
            },
            dispose:function () {
                $(body).off(".zionrows").children().each(function () {
                    if (this._zuiEndEdit) this._zuiEndEdit();
                });
                $(owner).off(".zionrows");
                $(body).children().off(".zionrows").each(function () { this.oncontextmenu=null; });
            }
        };
    }
    ZUI.collection = {attach:attach};
});
