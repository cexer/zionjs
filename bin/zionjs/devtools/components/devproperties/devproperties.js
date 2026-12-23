ZUI.component("devproperties", {
    mount: function (dom) {
        function connect(options) {
            var t=options.text, api=ZionJS;
            var status=options.status, send=options.send, attrs={}, lastInfo=null;
            var styleMode="", styles=null;
            var editing=null, editSeq=0, debounce=null;
            function endEdit() {
                clearTimeout(debounce);
                var cell=editing && editing.cell, css=editing && editing.kind==="css";
                editing=null;
                if (cell) {
                    $("#editValue").editbox.finish();
                    $(cell).removeClass("invalid");
                }
                if (cell && css) renderStyles();
                else if (cell && lastInfo) properties(lastInfo.values,lastInfo.rules);
                $("#editing").removeClass("inlineEdit");
                $("#editing").prop("hidden",true).removeClass("invalid");
                $("#editHint").prop("hidden",false);
                ZUI.layout();
            }
            function updateEdit(op) {
                clearTimeout(debounce);
                if (!editing) return;
                api.call("edit",{
                    op:op,id:editing.id,instance:editing.instance,kind:editing.kind,rule:editing.rule,
                    key:$("#editName").val(),value:$("#editValue").val()
                });
                if (op==="cancel" || op==="blur") endEdit();
            }
            function cancelEdit() { if (editing) updateEdit("cancel"); }
            function beginEdit(item,cell) {
                if (!lastInfo || !lastInfo.instance) { status(t("empty")); return; }
                if (editing && cell && editing.cell===cell) return;
                var field=cell && $(cell).attr("field"), list=cell && $(cell).closest(".zui-listbox");
                cancelEdit();
                if (cell && !document.body.contains(cell)) {
                    cell=list.find("[field="+field+"]").filter(function () {
                        var edit=$(this).data("edit");
                        return edit && edit.key===item.key && edit.rule===item.rule;
                    })[0];
                    if (!cell) return;
                }
                editing={id:++editSeq,instance:lastInfo.instance,kind:item.kind,rule:item.rule || "",cell:cell};
                $("#editing").attr("height",cell ? "40" : "80").toggleClass("inlineEdit",!!cell);
                $("#editHint").prop("hidden",true);
                $("#editing").prop("hidden",false);
                $("#editName").val(item.key || "").prop("readOnly",!!item.key);
                editing.initial=String(item.value==null ? "" : item.value);
                $("#editValue").val(editing.initial);
                status(t(item.rule?"sharedRule":item.kind==="attribute"?"attrEdit":"override"));
                ZUI.layout();
                if (cell) $("#editValue").editbox.inline(cell,item.value);
                else $(item.key?"#editValue":"#editName").focus().select();
            }
            function editable(element,item) {
                return element.addClass("editable").data("edit",item).attr("title",t("editTip"));
            }
            $("#editValue").on("accept",function () { updateEdit("apply"); }).on("cancel",cancelEdit)
                .on("editblur",function () {
                    if (editing && editing.cell) updateEdit(this.value===editing.initial ? "cancel" : "blur");
                });
            $("#editing").on("mousedown","button",function (event) {
                if (editing && editing.cell) event.preventDefault();
            });
            $("#properties").on("dblclick",".editable",function (e) {
                if (e.target.tagName==="INPUT") return;
                beginEdit($(this).data("edit"),this);
            });
            $("#properties").on("dblclick",".declaration [field=text]",function () {
                $(this).siblings(".editable").trigger("dblclick");
            });
            $("#addField").on("click",function () { beginEdit({kind:styleMode?"css":"attribute"}); });
            $("#editName,#editValue").on("input",function () {
                clearTimeout(debounce);
                if ($("#editName").val()) debounce=setTimeout(function () { updateEdit("preview"); },90);
            }).on("keydown",function (e) {
                if (editing && editing.cell) return;
                if (e.which===13 || e.which===27) {
                    e.preventDefault();
                    updateEdit(e.which===13?"apply":"cancel");
                }
            });
            $("#commitEdit").on("click",function () { updateEdit("apply"); });
            $("#cancelEdit").on("click",cancelEdit);
            $("#deleteEdit").on("click",function () { updateEdit("remove"); });
            api.on("edited",function (response) {
                if (response.op==="blur") {
                    if (!editing) status(response.error || t("temporary"));
                    return;
                }
                if (!editing || editing.id!==response.id) return;
                $("#editing").toggleClass("invalid",!!response.error);
                if (editing.cell) $(editing.cell).toggleClass("invalid",!!response.error);
                if (response.error) status(response.error);
                else {
                    status(t("temporary"));
                    if (response.op!=="preview") endEdit();
                }
            });


            function properties(values,rules) {
                rules=rules || {};
                var keys=["width","height","x","y"], rows=[];
                rows.push({name:t("nameLabel"),declared:t("configLabel"),rule:t("ruleLabel"),current:t("liveLabel"),header:true});
                [attrs,rules,values].forEach(function (data) {
                    Object.keys(data).forEach(function (key) { if (keys.indexOf(key)<0) keys.push(key); });
                });
                keys.forEach(function (key) {
                    var declared=attrs[key], actual=values[key];
                    var masked=attrs.kind==="password" || values.type==="password";
                    if (key==="value" && masked) declared=actual="••••";
                    var rule=rules[key], label=null;
                    if (rule) {
                        label=String(rule[0]);
                        if (rule[1]==="default") label+=" ("+t("fromDefault")+")";
                        else if (rule[1]==="parent") label+=" ("+t("fromParent")+")";
                        else if (rule[1]!=="attribute") label+=" ("+rule[1]+")";
                        else if (lastInfo && lastInfo.edits && lastInfo.edits[key]!==undefined) label+=" ("+t("fromEdit")+")";
                        else if (declared==null || String(declared)!==String(rule[0])) label+=" ("+t("fromTemplate")+")";
                        if (actual==null && /^(spacing|row-gap|inset|padding|minimum)$/.test(key)) actual=rule[0];
                    }
                    var row={name:key,declared:declared==null?"—":declared,rule:label==null?"—":label,
                        current:actual==null?"—":actual,changed:actual!=null && declared!=null && String(declared)!==String(actual)};
                    if (!(masked && key==="value") && !/^(?:(?:type|field|page|style|src|href|axis|layout-engine)$|data-z-|zui-)/.test(key)) {
                        row.edit=rule && rule[1]!=="parent" ? rule[0] : actual!=null ? actual : declared;
                        row.original=declared==null || key==="class" ? row.edit : declared;
                    }
                    rows.push(row);
                });
                var list=$("#values"), control=list.listbox;
                function decorate(node,row) {
                    $(node).toggleClass("columnNames",!!row.header);
                    var current=$(node).children("[field=current]").toggleClass("changed",!!row.changed);
                    if (row.edit!=null) {
                        editable(current,{kind:"attribute",key:row.name,value:row.edit});
                        editable($(node).children("[field=declared]"),{kind:"attribute",key:row.name,value:row.original});
                    }
                }
                if (editing && editing.cell && editing.kind==="attribute") {
                    var byName=Object.create(null);
                    rows.forEach(function (row) { byName[row.name]=row; });
                    list.children().each(function (i) {
                        var row=byName[$(this).children("[field=name]").text()];
                        if (row) control.update(i,row,decorate);
                    });
                } else {
                    var offset=list.scrollTop();
                    control.rows(rows,{selectable:false,decorate:decorate});
                    list.scrollTop(offset);
                }
            }
            function setStyleMode(mode) {
                cancelEdit();
                styleMode=mode;
                $("#styleRows,#computedRows").each(function () { $(this).listbox.rows([]); }).scrollTop(0);
                styles=null;
                send("styles",mode);
            }
            function renderStyles() {
                if (!styles || !styleMode || (editing && editing.cell && editing.kind==="css")) return;
                var view=$(styleMode==="computed"?"#computedRows":"#styleRows"), offset=view.scrollTop();
                var filter=$(styleMode==="computed"?"#computedFilter":"#styleFilter").val().toLowerCase(), rows=[];
                function block(items,rule) {
                    var title=rule ? rule.selector+" "+rule.file : "";
                    var matches=title.toLowerCase().indexOf(filter)>=0;
                    var lines=[];
                    items.forEach(function (pair) {
                        var line=pair[0]+": "+pair[1]+(pair[2]?" !"+pair[2]:"")+";";
                        if (matches || line.toLowerCase().indexOf(filter)>=0)
                            lines.push({text:pair[0]+": ",display:line.substring(pair[0].length+2),
                                key:pair[0],value:pair[1]+(pair[2]?" !"+pair[2]:""),rule:rule && rule.id});
                    });
                    if (!lines.length) return;
                    if (rule) {
                        if (rule.file) rows.push({text:rule.file,file:rule.file});
                        else if (rule.selector!=="element.style") rows.push({text:t("inline")});
                        rows.push({text:rule.selector,selector:true});
                    }
                    Array.prototype.push.apply(rows,lines);
                }
                if (styles.target) {
                    if (styleMode==="computed") block(styles.items);
                    else styles.items.forEach(function (rule) { block(rule.properties,rule); });
                }
                if (!rows.length) rows.push({text:styles.target ? t("noStyles") : t("empty")});
                view.listbox.rows(rows,{selectable:false,decorate:function (node,row) {
                    var label=$(node).children("[field=text]");
                    if (row.file) label.addClass("sourceLink").data("file",row.file);
                    if (row.selector) label.addClass("selector");
                    if (row.key) {
                        $(node).addClass("declaration");
                        editable($(node).children("[field=display]"),{kind:"css",key:row.key,value:row.value,rule:row.rule});
                    } else $(node).children("[field=display]").prop("hidden",true);
                }});
                view.scrollTop(offset);
            }
            $(dom).on("input","#styleFilter,#computedFilter",renderStyles);
            api.on("styles",function (data) {
                if (data.mode!==styleMode) return;
                styles=data;
                renderStyles();
            });
            return {
                mode:setStyleMode,
                refresh:renderStyles,
                cancel:cancelEdit,
                reset:function () {
                    if (editing) endEdit();
                    styles=null;
                    $("#styleRows,#computedRows").each(function () { $(this).listbox.rows([]); });
                },
                clearStyles:function () {
                    styles=null;
                    $("#styleRows").listbox.rows([]);
                },
                show:function (info,attributes,hasSource) {
                    lastInfo=info;
                    attrs=attributes;
                    if (info || hasSource) properties(info ? info.values : {},info && info.rules);
                    else $("#values").listbox.rows([]);
                }
            };
        }
        return {connect:connect};
    }
});
