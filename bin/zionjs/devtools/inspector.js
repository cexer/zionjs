(function ($, api) {
    "use strict";
    var settings=api.call("settings"), lang=settings.os, nodes=[], file="", selected=0;
    var tree=$("#tree"), filter=$("#filter"), paused=false, current="events";
    var streams={events:[], console:[]}, commands=[], cursor=0, lastInfo=null, attrs={};
    var styleMode="", styles=null;
    var labels={
        editTip:["Double-click a value to edit","双击值编辑"], addField:["+ Add","添加"],
        commitEdit:["Apply","应用"], cancelEdit:["Cancel","取消"], deleteEdit:["Remove","移除"],
        sharedRule:["Shared CSS rule · Changes affect all matches","修改这条 CSS 规则会影响所有匹配节点"],
        override:["Inline CSS override on the picked element","仅覆盖选中元素的行内样式"],
        attrEdit:["Edit the live component root · No file writes","修改组件根节点的运行时属性，不写入文件"],
        temporary:["Preview only · Reload to reset","仅修改预览，重新加载可还原"],
        editName:["Name","名称"],editValue:["Value","值"],
        open:["Open XML…","打开 XML…"], reload:["Reload","刷新"], pick:["Pick","拾取"],
        auto:["Auto reload","自动刷新"], toolLabel:["Tool","工具"], previewLabel:["Preview","预览"],
        find:["Filter tags or IDs","筛选标签或 ID"], filter:["Filter events","筛选事件"],
        consoleFilter:["Filter output","筛选输出"], eventTab:["Events","事件"], consoleTab:["Console","控制台"],
        run:["Run","执行"], pause:["Pause","暂停"], resume:["Resume","继续"], clear:["Clear","清空"],
        propertyLabel:["Props","属性"], rulesTab:["CSS","CSS 规则"], computedTab:["Computed","计算样式"],
        ruleLabel:["Rule","生效规则"], fromDefault:["default","默认"], fromTemplate:["template","模板"], fromParent:["parent","父级"], fromEdit:["edit","临时"],
        styleFilter:["Filter styles","筛选样式"], noStyles:["No matching styles","没有匹配的样式"],
        inline:["Inline stylesheet","内嵌样式"], nameLabel:["Name","属性"], configLabel:["Declared","配置值"],
        liveLabel:["Current","当前值"], empty:["Pick an element · Ctrl+Shift+C","拾取元素 · Ctrl+Shift+C"],
        command:["JavaScript in preview · Enter runs · $0 is the selection","在预览中执行 JavaScript · 回车运行 · $0 为选中元素"],
        loaded:["Loaded","已加载"], closed:["Preview closed · Reload to reopen","预览已关闭，点击刷新重新打开"],
        failed:["Preview failed","预览加载失败"], missing:["No visible instance for this XML node","此 XML 节点没有可见实例"],
        removed:["Instance removed","实例已移除"], source:["XML declaration","XML 声明"],
        html:["Rendered HTML","运行时 HTML"], copy:["Copy","复制"], all:["Select all","全选"],
        margin:["margin","外边距"], border:["border","边框"], padding:["padding","内边距"],
        content:["content","内容"], drop:["Drop a trusted XML file here","拖入可信的 XML 文件"],
        editor:["Open in default editor","使用默认编辑器打开"], unavailable:["No editor associated","未关联编辑器"],
        noReady:["No ready preview","预览尚未就绪"], themeError:["Theme unavailable","主题不可用"],
        dropped:["events dropped","条事件已丢弃"], themeModern:["Modern","现代"]
    };
    if (settings.attached) {
        labels.previewLabel=["Target","目标"];
        labels.temporary=["Live window only · Source unchanged","只修改当前窗口，源文件不变"];
        labels.command=["Run JavaScript in the live window · Enter to run · $0 selected element",
                        "在目标窗口执行 JavaScript · 回车运行 · $0 为选中元素"];
    }
    function t(key) { return labels[key][lang==="zh_CN"?1:0]; }
    function local(text) {
        return String(text).replace("Preview closed · Reload to reopen",t("closed"))
            .replace("No visible instance for this XML node",t("missing"))
            .replace("No editor associated",t("unavailable")).replace("Theme unavailable",t("themeError"))
            .replace("No ready preview",t("noReady")).replace("Preview failed",t("failed"))
            .replace(/^Loaded/,t("loaded"));
    }
    var statusText="";
    function status(text) {
        statusText=text;
        var display=text ? local(text) : t("drop");
        $("#status").text(display).attr("title",display);
    }
    function call(key,index) { return api.call(key,{index:index || 0}); }
    function send(key,value) { return api.call(key,{value:value}); }
    function link(id, text, destination) {
        $(id).text(text).data("file",destination || "").toggleClass("missing",!destination)
            .attr("title",destination ? t("editor")+" · "+text : "");
    }
    function source(index, scroll) {
        if (selected!==index) {
            styles=null;
            $("#styleRows").listbox.rows([]);
        }
        selected=index;
        var row=nodes[index-1];
        attrs=row ? call("attributes",index) : {};
        tree.children().removeClass("selected");
        link("#location",row ? file+":"+row[1] : t("source"),row ? "xml" : "");
        $("#xml").text(row ? call("source",index) : "");
        var item=tree.children('[data-index="'+index+'"]').addClass("selected")[0];
        if (item && scroll) {
            var top=item.offsetTop;
            if (top<tree.scrollTop() || top+24>tree.scrollTop()+tree.height())
                tree.scrollTop(Math.max(0,top-45));
        }
    }
    function outline() {
        var match=$("#find").val().toLowerCase(), rows=[];
        nodes.forEach(function (row,i) {
            if (row[2].toLowerCase().indexOf(match)<0) return;
            rows.push({index:i+1,indent:match?0:row[0]*12,text:row[1]+"  "+row[2]});
        });
        tree.listbox.rows(rows,{
            selectable:false,
            decorate:function (node,row) {
                $(node).attr("data-index",row.index).css("padding-left",8+row.indent)
                    .toggleClass("selected",row.index===selected);
            }
        });
    }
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
        $("#properties").removeClass("editing inlineEdit");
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
        $("#properties").addClass("editing").toggleClass("inlineEdit",!!cell);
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
    function model(data) {
        var host=$("#model").prop("hidden",!data);
        if (!data) return;
        ["margin","border","padding"].forEach(function (key) {
            var layer=host.find("."+key);
            layer.children(".legend").text(t(key));
            ["top","right","bottom","left"].forEach(function (side,i) {
                layer.children("."+side).text(data[key][i]);
            });
        });
        host.find(".content").text(t("content")+" "+data.content.join(" × "));
    }
    function details(info) {
        lastInfo=info;
        var row=nodes[selected-1];
        $("#target").text(info ? info.target : row ? row[2] : t("empty"));
        $("#bounds").text(info ? "x "+info.rect[0]+"   y "+info.rect[1]+"   ·   "+info.rect[2]+" × "+info.rect[3]+" px" : "");
        $("#path").text(info ? info.path : "");
        model(info && info.model);
        link("#template",info && info.template || t("html"),info && info.template);
        $("#html").text(info ? info.html : "");
        if (info || row) properties(info ? info.values : {},info && info.rules);
        else $("#values").listbox.rows([]);
    }
    function inspect(index,instance) {
        cancelEdit();
        source(index,false);
        details(null);
        api.call("inspect",{index:index,instance:instance || 0});
    }
    function color(group,name) {
        if (group==="DOM") {
            if (/^(click|dblclick|contextmenu)$/.test(name)) return "click";
            if (/^key/.test(name)) return "keyboard";
            if (/^(focus|blur)$/.test(name)) return "focus";
            if (/^(input|change|submit|select)$/.test(name)) return "control";
            return "pointer";
        }
        return {ZUI:"framework",Component:"control",jQuery:"jquery",Native:"bridge",
            "From host":"bridge",Inspect:"inspect",Host:"host"}[group] || "host";
    }
    function pad(n) { return n<10 ? "0"+n : n; }
    function logRow(record) {
        if (current==="console") return {
            tone:record[1].replace("console.",""),
            text:({input:"> ",result:"← "}[record[1]] || record[1]+"  ")+record[2]
        };
        var time=new Date(record[0]);
        return {
            tone:color(record[1],record[2]),index:record[5],instance:record[6],category:record[1],
            time:[time.getHours(),time.getMinutes(),time.getSeconds()].map(pad).join(":")+"."+
                ("00"+time.getMilliseconds()).slice(-3),
            text:record.slice(2,5).join("  ")
        };
    }
    function append(key,batch,reset) {
        if (!reset) {
            if ((key==="events" && paused) || !batch.length) return;
            streams[key]=streams[key].concat(batch).slice(-1000);
        }
        if (current!==key) return;
        var log=$("#"+key)[0], match=filter.val().toLowerCase();
        var follow=reset || log.scrollTop+log.clientHeight>=log.scrollHeight-6;
        var options={selectable:false,limit:1000,decorate:function (node,row) {
            $(node).addClass(row.tone);
            if (row.index) $(node).attr("data-index",row.index);
            if (row.instance) $(node).attr("data-instance",row.instance);
        }};
        var rows=batch.filter(function (record) {
            return record.join(" ").toLowerCase().indexOf(match)>=0;
        }).map(logRow);
        if (reset) $(log).listbox.rows(rows,options);
        else if (rows.length) $(log).listbox.append(rows,options);
        if (follow) log.scrollTop=log.scrollHeight;
        $("#count").text(streams[key].length+" / 1000");
    }
    function redraw() { append(current,streams[current],true); }
    function mode(key) {
        current=key;
        var consoleMode=key==="console";
        $("#pause").prop("hidden",consoleMode);
        filter.val("").attr("placeholder",t(consoleMode?"consoleFilter":"filter"));
        redraw();
        if (consoleMode) $("#command").focus();
    }
    function run() {
        var field=$("#command"), code=field.val();
        if (!/\S/.test(code)) return;
        send("execute",code);
        if (commands[commands.length-1]!==code) commands.push(code);
        if (commands.length>100) commands.shift();
        cursor=commands.length;
        field.val("").focus();
    }
    function translate() {
        var dictionary={};
        Object.keys(labels).forEach(function (key) { dictionary[key]=t(key); });
        ZI18N.init(dictionary);
        ["editTip","addField","commitEdit","cancelEdit","deleteEdit","open","pick","reload","toolLabel","previewLabel","propertyLabel",
            "rulesTab","computedTab","eventTab","consoleTab","clear","run"].forEach(function (k) {
            $("#"+k).text(t(k));
        });
        $("#watch").siblings("[i18n]").text(t("auto"));
        $("#pause").text(t(paused?"resume":"pause"));
        $("#editName").attr("placeholder",t("editName"));
        $("#editValue").attr("placeholder",t("editValue"));
        $("#find").attr("placeholder",t("find"));
        $("#styleFilter,#computedFilter").attr("placeholder",t("styleFilter"));
        renderStyles();
        $("#command").attr("placeholder",t("command"));
        filter.attr("placeholder",t(current==="console"?"consoleFilter":"filter"));
        $("#pick").attr("title",t("pick")+" (Ctrl+Shift+C)");
        $("#open").attr("title",t("open"));
        $("#command").attr("title",t("command"));
        $("#reload").attr("title",t("reload")+" (Ctrl+R)");
        $("#toolTheme,#previewTheme").find("option[value=modern]").text(t("themeModern"));
        status(statusText);
        window.sync(lang);
        source(selected,false);
        details(lastInfo);
    }
    function tabs(strip,host,names,activate) {
        var control=$(strip).tabstrip.bind($(host),t,function (name) {
            control.select(name);
            activate(name);
            ZUI.layout();
        });
        names.forEach(function (name) { control.prepare(name); });
        control.select(names[0]);
    }
    tabs("#propertyTabs","#propertyPages",["propertyView","rulesView","computedView"],function (name) {
        setStyleMode(name==="rulesView" ? "rules" : name==="computedView" ? "computed" : "");
    });
    tabs("#logTabs","#logPages",["eventPage","consolePage"],function (name) {
        mode(name==="eventPage" ? "events" : "console");
    });
    function configure() {
        if (settings.attached) {
            $("#open").hide();
            $("#watch").closest("label").hide();
        }
        // Restore the outer limits before sizing their nested panes.
        ["streamSplit","propertySplit","treeSplit",
         "infoSplit","fileSplit","stopsSplit","stackSplit"].forEach(function (id) {
            var split=$("#"+id);
            if (settings[id]>0) split[0].value=settings[id];
            split.on("change",function () {
                api.call("split",{value:id,index:Math.round(this.value)});
            });
        });
        var languages=[{name:"zh_CN",displayName:"简体中文"},{name:"en_US",displayName:"English"}];
        var themes=settings.themes.map(function (key) {
            return {name:key,displayName:{win98:"Win98",winxp:"Windows XP",modern:t("themeModern")}[key] || key};
        });
        $("#toolLang").dropbox.options(languages,lang,function (value) { lang=value; translate(); });
        $("#toolTheme").dropbox.options(themes,ZUI.theme(),function (value) { ZUI.theme(value); });
        $("#previewLang").dropbox.options(languages,lang,function (value) { send("language",value); });
        $("#previewTheme").dropbox.options(themes,"win98",function (value) { send("theme",value); });
        translate();
        mode("events");
        setStyleMode("");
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
    $("#styleFilter,#computedFilter").on("input",renderStyles);
    api.on("styles",function (data) {
        if (data.mode!==styleMode) return;
        styles=data;
        renderStyles();
    });
    $("#open,#reload,#pick").on("click",function () { call(this.id); });
    $("#watch").on("change",function () { api.call("watch",{enabled:this.checked}); });
    $("#pause").on("click",function () { paused=!paused; $(this).text(t(paused?"resume":"pause")); });
    $("#clear").on("click",function () { streams[current]=[]; redraw(); });
    $("#run").on("click",run);
    $("#command").on("keydown",function (e) {
        if (e.which===13 && !e.shiftKey) { e.preventDefault(); run(); }
        if ((e.which===38 || e.which===40) && this.value.indexOf("\n")<0) {
            e.preventDefault();
            cursor=Math.max(0,Math.min(commands.length,cursor+(e.which===38?-1:1)));
            this.value=commands[cursor] || "";
        }
    });
    $("#workbench").on("click",".sourceLink",function (event) {
        event.preventDefault();
        var file=$(this).data("file");
        if (file) send("openSource",file);
    });
    $("#find").on("input",function () { call("hover",0); outline(); });
    filter.on("input",redraw);
    tree.on("mouseover","[data-index]",function () { call("hover",Number($(this).attr("data-index"))); });
    tree.on("mouseleave","[data-index]",function () { call("hover",0); });
    tree.on("mouseleave",function () { call("hover",0); });
    tree.add("#events").on("click","[data-index]",function () {
        var index=Number($(this).attr("data-index"));
        if (nodes[index-1]) inspect(index,Number($(this).attr("data-instance")));
    });
    document.addEventListener("keydown",function (e) {
        if (!e.ctrlKey || e.shiftKey || e.altKey || e.keyCode!==82) return;
        e.preventDefault();
        e.stopImmediatePropagation();
        if (!e.repeat) $("#reload:enabled").trigger("click");
    },true);
    $(document).on("keydown",function (e) {
        if (e.which===116 && !e.shiftKey && $("#debugger").is("[hidden]") && !settings.attached) call("reload");
        if (e.ctrlKey && e.shiftKey && e.which===67) call("pick");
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
    api.on("status",status);
    api.on("document",function (data) {
        if (editing) endEdit();
        if (file!==data.file) {
            streams.console=[];
            commands=[];
            cursor=0;
            $("#command").val("");
        }
        var prior=file===data.file && nodes[selected-1], index=selected;
        file=data.file;
        nodes=data.nodes;
        selected=0;
        styles=null;
        $("#styleRows,#computedRows").each(function () { $(this).listbox.rows([]); });
        streams.events.forEach(function (record) { record[5]=0; });
        redraw();
        outline();
        $("#pick").removeClass("active");
        source(0,false);
        details(null);
        if (prior && nodes[index-1] && prior[2]===nodes[index-1][2]) inspect(index);
    });
    api.on("batch",function (batch) {
        $("#pick").toggleClass("active",batch.picking);
        if (batch.theme) $("#previewTheme").val(batch.theme);
        if (batch.language) $("#previewLang").val(batch.language);
        var info=batch.selection;
        if (info && !info.gone) {
            var changed=!lastInfo || lastInfo.instance!==info.instance;
            if (editing && editing.instance!==info.instance) cancelEdit();
            if (changed) { source(info.source,true); $("#scroll").scrollTop(0); }
            if (changed || JSON.stringify(lastInfo)!==JSON.stringify(info)) details(info);
        } else if (info) { cancelEdit(); details(null); $("#bounds").text(t("removed")); }
        if (batch.dropped) batch.events.push([Date.now(),"Host",batch.dropped+" "+t("dropped")]);
        append("events",batch.events);
    });
    api.on("log",function (items) {
        append("events",items.map(function (text) { return [Date.now(),"Host",local(text)]; }));
    });
    api.on("console",function (items) {
        append("console",items.map(function (item) { return [Date.now(),item.kind,item.text]; }));
    });
    api.on("languageChanged",translate);
    api.ready(configure);
}(jQuery,ZionJS));
