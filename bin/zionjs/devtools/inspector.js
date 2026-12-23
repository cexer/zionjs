(function ($, api) {
    "use strict";
    var settings=api.call("settings");
    var preview=!settings || !settings.themes;
    if (preview) settings={os:/^zh/i.test(navigator.language)?"zh_CN":"en_US",themes:["win98","winxp","modern"]};
    var lang=settings.os, nodes=[], file="", selected=0;
    var lastInfo=null, attrs={};
    var labels={
        previewOnly:["Preview only · Use zdevtools.exe or F12 to inspect a target","界面预览 · 请使用 zdevtools.exe 或 F12 连接目标"],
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
    function call(key,index) { if (preview) return; return api.call(key,{index:index || 0}); }
    function send(key,value) { if (preview) return; return api.call(key,{value:value}); }
    var detailsView=detailsController();
    var props=propertiesController({text:t,status:status,send:send});
    var stream=streamController({text:t,send:send,inspect:inspect});
    var outline=outlineController({
        inspect:inspect,
        hover:function (index) { call("hover",index); }
    });
    function source(index, scroll) {
        if (selected!==index) props.clearStyles();
        outline.select(index,scroll);
        selected=index;
        var row=nodes[index-1];
        attrs=row ? call("attributes",index) : {};
        detailsView.source(row,file,row ? call("source",index) : "");
    }
    function details(info) {
        lastInfo=info;
        var row=nodes[selected-1];
        detailsView.show(info,row);
        props.show(info,attrs,!!row);
    }
    function inspect(index,instance) {
        props.cancel();
        source(index,false);
        details(null);
        api.call("inspect",{index:index,instance:instance || 0});
    }
    function translate() {
        var dictionary={};
        Object.keys(labels).forEach(function (key) { dictionary[key]=t(key); });
        ZI18N.init(dictionary);
        ["editTip","addField","commitEdit","cancelEdit","deleteEdit","open","pick","reload","toolLabel","previewLabel","propertyLabel",
            "rulesTab","computedTab","eventTab","consoleTab","clear","run"].forEach(function (k) {
            $("#"+k).text(t(k));
        });
        ZUI.emit("devlanguage",lang,preview);
        stream.translate();
        $("#editName").attr("placeholder",t("editName"));
        $("#editValue").attr("placeholder",t("editValue"));
        $("#find").attr("placeholder",t("find"));
        $("#styleFilter,#computedFilter").attr("placeholder",t("styleFilter"));
        props.refresh();
        $("#command").attr("placeholder",t("command"));
        $("#pick").attr("title",t("pick")+" (Ctrl+Shift+C)");
        $("#open").attr("title",t("open"));
        $("#command").attr("title",t("command"));
        $("#reload").attr("title",t("reload")+" (Ctrl+R)");
        status(preview?t("previewOnly"):statusText);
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
        props.mode(name==="rulesView" ? "rules" : name==="computedView" ? "computed" : "");
    });
    tabs("#logTabs","#logPages",["eventPage","consolePage"],function (name) {
        stream.mode(name==="eventPage" ? "events" : "console");
    });
    function configure() {
        // Restore the outer limits before sizing their nested panes.
        ["streamSplit","propertySplit","treeSplit",
         "infoSplit","fileSplit","stopsSplit","stackSplit"].forEach(function (id) {
            var split=$("#"+id);
            if (settings[id]>0) split[0].value=settings[id];
            if (!preview) split.on("change",function () {
                api.call("split",{value:id,index:Math.round(this.value)});
            });
        });
        ZUI.emit("devconfigure",{settings:settings,send:send,text:t,language:function (value) {
            lang=value;
            translate();
        }});
        translate();
        stream.mode("events");
        if (preview) {
            $("#open,#pick,#reload,#watch,#previewTheme,#previewLang,#run,#command,#addField").prop("disabled",true);
        } else props.mode("");
    }
    $("#open,#reload,#pick").on("click",function () { call(this.id); });
    $("#watch").on("change",function () { api.call("watch",{enabled:this.checked}); });
    ZUI.on("devsource",function (file) { send("openSource",file); });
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
    api.on("status",status);
    api.on("document",function (data) {
        props.reset();
        stream.reset(file!==data.file);
        var prior=file===data.file && nodes[selected-1], index=selected;
        file=data.file;
        nodes=data.nodes;
        selected=0;
        outline.load(nodes);
        $("#pick").attr("aria-pressed","false");
        source(0,false);
        details(null);
        if (prior && nodes[index-1] && prior[2]===nodes[index-1][2]) inspect(index);
    });
    api.on("batch",function (batch) {
        $("#pick").attr("aria-pressed",String(!!batch.picking));
        if (batch.theme) $("#previewTheme").val(batch.theme);
        if (batch.language) $("#previewLang").val(batch.language);
        var info=batch.selection;
        if (info && !info.gone) {
            var changed=!lastInfo || lastInfo.instance!==info.instance;
            if (changed) props.cancel();
            if (changed) { source(info.source,true); detailsView.reset(); }
            if (changed || JSON.stringify(lastInfo)!==JSON.stringify(info)) details(info);
        } else if (info) { props.cancel(); details(null); detailsView.removed(); }
        if (batch.dropped) batch.events.push([Date.now(),"Host",batch.dropped+" "+t("dropped")]);
        stream.append("events",batch.events);
    });
    api.on("log",function (items) {
        stream.append("events",items.map(function (text) { return [Date.now(),"Host",local(text)]; }));
    });
    api.on("console",function (items) {
        stream.append("console",items.map(function (item) { return [Date.now(),item.kind,item.text]; }));
    });
    api.on("languageChanged",translate);
    api.ready(configure);
}(jQuery,ZionJS));
