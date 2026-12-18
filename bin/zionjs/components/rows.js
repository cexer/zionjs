ZUI.install(function (runtime) {
    "use strict";
    var clear=runtime.clear, notify=runtime.notify, part=runtime.part;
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
            node._zuiParts = node._zuiParts || {};
            node._zuiParts.item = items[0].cloneNode(true);
            if (items.length===1 && items[0].querySelector("[field]")) {
                clear(node);
                return;
            }
        }
        items.forEach(function (row) {
            bindRow(node,body,row,undefined,{});
        });
    }
    function bindRow(owner,body,row,record,options) {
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
            command(detail.action,record,detail.checked);
        });
        if (selectable) $(row).on("click.zionrows",select);
        if (owner._zuiParts && owner._zuiParts.menu) row.oncontextmenu=function (event) {
            if (selectable) select();
            runtime.emit("popup",{owner:owner,event:event,record:record,choose:options.choose || command});
        };
        if (options.selected && options.selected(record)) select();
    }
    function render(owner, body, key, records, options) {
        runtime.emit("beforeRows",owner);
        $(body).children().each(function () { ZUI.unmount(this); });
        $(body).empty();
        records.forEach(function (record) {
            var row = part(owner,key);
            var fields = row.querySelectorAll("[field]");
            Array.prototype.forEach.call(fields,function (node) {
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
            });
            runtime.mount(row);
            bindRow(owner,body,row,record,options);
            body.appendChild(row);
            if (options.decorate) options.decorate(row, record);
            if ($(row).hasClass("selected")) row.scrollIntoView(false);
        });
    }
    runtime.provide("rows",function (owner, body, key) {
        mountCollection(owner,body,key);
        return {
            rows:function (records,options) { render(owner,body,key,records,options || {}); },
            dispose:function () {
                $(owner).off(".zionrows");
                $(body).children().off(".zionrows").each(function () { this.oncontextmenu=null; });
            }
        };
    });
});
