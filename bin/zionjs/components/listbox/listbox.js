ZUI.install(function () {
    "use strict";
    function tokenAt(node,x,y) {
        var text=node.firstChild;
        if (!text || text.nodeType!==3) return;
        var value=text.nodeValue, range=document.createRange(), start=0, end=value.length;
        // Measure actual glyphs so tabs, wide characters and horizontal scrolling work.
        range.setStart(text,0);
        while (start<end) {
            var mid=(start+end)>>1;
            range.setEnd(text,mid+1);
            if (range.getBoundingClientRect().right<=x) start=mid+1;
            else end=mid;
        }
        if (start===value.length || !/[a-zA-Z0-9_$]/.test(value.charAt(start))) return;
        range.setStart(text,start);
        range.setEnd(text,start+1);
        var rect=range.getBoundingClientRect();
        if (x<rect.left || y<rect.top || y>rect.bottom) return;
        var word=value.slice(0,start+1).match(/[a-zA-Z0-9_$.]+$/)[0]+value.slice(start+1).match(/^[a-zA-Z0-9_$]*/)[0];
        if (/^[a-zA-Z_$][\w$]*(\.[a-zA-Z_$][\w$]*)*$/.test(word)) return word;
    }

    // A row description contains presentation data only. The caller never
    // needs a selector for a field, a generated row or the inline editor.
    function present(node,record,options) {
        var row=$(node), style=options.describe(record) || {};
        if (style.title) row.attr("title",style.title);
        if (style.tone) row.attr("tone",style.tone);
        if (style.badge) row.attr("badge",style.badge);
        row.toggleClass("expandable",!!style.expandable).toggleClass("expanded",!!style.expanded)
            .toggleClass("editable",!!style.editable).toggleClass("method",style.tone==="method")
            .toggleClass("header",!!style.header).toggleClass("columns",!!style.cells);
        row.children("[field]").each(function () {
            var field=this.getAttribute("field"), cell=$(this);
            var part=style.cells && style.cells[field] || {};
            cell.toggleClass("changed",!!part.changed).toggleClass("editable",!!part.edit)
                .prop("hidden",!!part.hidden).data("edit",part.edit || null);
            if (part.edit && options.editHint) cell.attr("title",options.editHint);
        });
    }
    ZUI.component("listbox", {
        mount:function (dom) {
            var list=ZUI.collection.attach(dom,dom,"item");
            var instance=controller(dom,list);
            this.dispose=instance.dispose;
            return instance;
        },
        unmount:function () { this.dispose(); }
    });
    var controller=function (dom,list) {
        var host=$(dom), lines=host.attr("mode")==="code", options={};
        function decorate(node,record) {
            if (options.describe) present(node,record,options);
            if (options.decorate) options.decorate(node,record);
            if (lines) {
                var code=record.code.trim();
                $(node).toggleClass("comment",/^(\/\/|--|<!--)/.test(code))
                    .toggleClass("declaration",/^(function |local |var |<)/.test(code));
            }
        }
        function render(method,items,config) {
            options=config || {};
            list[method](items,$.extend({},options,{decorate:decorate}));
        }
        // Expansion and pending reads belong to this binding, not the records.
        // Ignore completions from an earlier dataset or an unmounted list.
        var redrawTree=null;
        function tree(items,config) {
            function branch(records,parent) {
                return records.map(function (item) {
                    return {item:item,parent:parent,depth:parent ? parent.depth+1 : 0};
                });
            }
            var roots=branch(items,null);
            function draw() {
                if (redrawTree!==draw) return;
                var offset=host.scrollTop(), visible=[];
                function visit(node) {
                    var parent=node.parent && node.parent.item;
                    var record=config.row(node.item,parent,node.depth);
                    node.expandable=node.depth<(config.maxDepth || 32) && !!record.expandable;
                    visible.push($.extend({},record,{node:node}));
                    if (node.open && node.children) node.children.forEach(visit);
                }
                roots.forEach(visit);
                render("rows",visible,{
                    selectable:false,
                    indentBase:19,indentStep:13,
                    indent:function (row) {return row.node.depth;},
                    describe:function (row) {
                        return {expandable:row.node.expandable,expanded:row.node.open,
                            editable:row.editable,tone:row.tone};
                    },
                    onActivate:function (row,field,event) {
                        var node=row.node;
                        if (!node.expandable) {
                            if (config.onActivate) config.onActivate(node.item,event);
                            return;
                        }
                        node.open=!node.open;
                        if (!node.open || node.children || node.loading) return draw();
                        node.loading=true;
                        config.children(node.item,function (records) {
                            if (redrawTree!==draw || !node.loading) return;
                            node.loading=false;
                            node.children=branch(records,node);
                            if (node.open) draw();
                        });
                    }
                });
                host.scrollTop(offset);
            }
            redrawTree=draw;
            draw();
        }
        host.on("click.zionrows",".zui-listitem",function (e) {
            if (this.parentNode!==dom) return;
            var field=$(e.target).closest("[field]",this).attr("field");
            if (options.onActivate) options.onActivate(this._zuiRecord,field,e);
        }).on("dblclick.zionrows",".zui-listitem",function (e) {
            if (this.parentNode!==dom || !options.onEditRequest || $(e.target).is("input,textarea")) return;
            var field=$(e.target).closest("[field]",this);
            if (!field.data("edit") && options.editField) field=$(this).children(".editable").first();
            var edit=field.data("edit"), key=field.attr("field");
            if (!edit) return;
            e.preventDefault();
            // A previous editor can redraw the rows as it closes.
            options.onEditRequest(edit,function (input,value) {
                var cell=host.children().children(".editable").filter(function () {
                    var data=$(this).data("edit");
                    return $(this).attr("field")===key && data && data.key===edit.key && data.rule===edit.rule;
                }).first();
                if (!cell.length) return false;
                $(input).editbox.inline(cell[0],value);
                return true;
            });
        });
        if (lines) host.on("mousemove.zionrows","[field=code]",function (e) {
            if (options.onWord) options.onWord(tokenAt(this,e.clientX,e.clientY),$(this).parent().index()+1,e);
        }).on("mouseleave.zionrows","[field=code]",function () {
            if (options.onWord) options.onWord(null);
        });
        return {
            dispose:function () { redrawTree=null; list.dispose(); },
            tree:tree,
            refresh:function () { if (redrawTree) redrawTree(); },
            rows:function (items,config) { redrawTree=null; render("rows",items,config); },
            append:function (items,config) { render("append",items,config); },
            select:list.select,
            update:function (index,row,fn) { list.update(index,row,fn || decorate); },
            patch:function (key,records) {
                var byKey=Object.create(null);
                records.forEach(function (row) { byKey[row[key]]=row; });
                host.children().each(function (index) {
                    var value=byKey[this._zuiRecord[key]];
                    if (value) list.update(index,value,decorate);
                });
            },
            mark:function (test) {
                host.children().each(function (i) {
                    var ok=test(i+1);
                    $(this).toggleClass("breakable",ok).find("[field=number]").attr("title",ok?"F9":"");
                });
            },
            highlight:function (cursor,current,marks,scroll) {
                var rows=host.children().removeClass("cursor current stop");
                if (cursor) rows.eq(cursor-1).addClass("cursor");
                if (current) rows.eq(current-1).addClass("current");
                marks.forEach(function (line) { rows.eq(line-1).addClass("stop"); });
                if (scroll && rows[cursor-1]) host.scrollTop(Math.max(0,rows[cursor-1].offsetTop-host.height()/3));
            }
        };
    };
});
