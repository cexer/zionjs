ZionJS.ready(function () {
    "use strict";
    function el(id) { return $("#" + $.escapeSelector(id))[0]; }
    var ui = ZUI, t = ZT, strip = el("tabs"), page = el("page");
    var log = el("events"), lines = [], sequence = 0, active;
    var tabs = $(strip).tabstrip.bind($(page), t, show, {isolated:true}), dialog = $("#ask").messagebox;
    var clicks = 0, draft = "Atlas", quality = 80, format = "PNG", checked = true;
    var jobs = ["Cover.png","Atlas.png","Poster.jpg","Preview.png","Banner.jpg","Icon.png"].map(function (file,i) {
        return {file:file,done:i<2};
    });

    function record(event, detail, source) {
        lines.push(++sequence + "  " + (source || active) + "." + event +
            (detail == null ? "" : "  " + String(detail).replace(/[\r\n]+/g," ").slice(0,140)));
        if (lines.length > 200) lines.shift();
        log.textContent = lines.join("\n");
        log.scrollTop = log.scrollHeight;
    }
    el("clear").onclick = function () {
        log.textContent = "";
        lines = [];
        sequence = 0;
    };
    function describe(node) {
        return node.id || node.name || node.getAttribute("invoke") || node.textContent.slice(0,28);
    }
    // The page host survives tab switches. Observe once, never rebind the log itself.
    ["click","dblclick","input","change","focus","blur","contextmenu","copy","scroll","keydown"].forEach(function (type) {
        page.addEventListener(type,function (e) {
            var node=e.target, detail=describe(node);
            if (node===page) return;
            if (type==="keydown") detail+=" keyCode="+e.keyCode;
            if (type==="input" || type==="change") {
                detail+=" = "+(node.type==="checkbox" ? node.checked : node.value);
                if (node.selectedIndex!==undefined) detail+=" ["+node.selectedIndex+"]";
            }
            if (type==="change" && node.getAttribute("role")==="separator") detail+=" = "+node.value+" px";
            if (type==="scroll") detail+=" y="+node.scrollTop;
            if (active==="attributes" && type==="click") {
                ["name","height","tooltip","placeholder"].forEach(function (key) {
                    if (node.hasAttribute(key)) detail+=" "+key+"="+node.getAttribute(key);
                });
            }
            record(type,detail);
        },true);
    });
    $(page).on("segment","#segDemo",function (e) {
        var value=e.originalEvent.detail.value;
        $("#segValue").text(value);
        record("change",value,"segment");
    }).on("click","#tipBtn",function () {
        ZUI.tip.show({anchor:this,node:el("tipBody"),onHide:function () {record("hide",null,"tip");}});
        record("show",null,"tip");
    });
    var folderNames=[];
    function renamed(item,key,previous) {
        if (key==="name") {
            folderNames[item.index]=item.name;
            $("#preview").text(item.name);
        }
        record("edit",previous+" -> "+item[key],key==="name" ? "listbox" : "gridbox");
    }
    function grid() {
        if (el("actions")) el("actions").disabled=!jobs.length;
        jobs.forEach(function (item) {
            item.icon=window.icon();
            item.state=t(item.done ? "demo.done" : "demo.pending");
        });
        function command(cmd,item) {
            record("command",cmd+" "+item.file);
            if (cmd==="remove") {
                dialog.show(t("g.confirm")+" "+item.file+"?",function (command) {
                    record(command,null,"messagebox");
                    if (command !== "accept") return;
                    jobs.splice(jobs.indexOf(item),1);
                    grid();
                });
                return;
            }
            if (cmd==="copy") jobs.push({file:item.file,done:false});
            else item.done=!item.done;
            grid();
        }
        $gridbox("#jobs").rows(jobs,{
            editor:"#row-editor",editable:"file",onEdit:renamed,
            selectable:true,command:command,choose:command,
            onColumnResize:function (_,widths) {record("resize",widths);},
            onSelect:function (item,index,field,value) {
                record("select",(index+1)+" / "+(field || "action")+" / "+item.file+" / "+value);
            }
        });
    }
    function folders() {
        var rows=[0,1,2,3,4].map(function (i) {return {index:i,name:folderNames[i] || t("g.folder"+i)};});
        $listbox("#folders").rows(rows,{editor:"#row-editor",editable:"name",onEdit:renamed,selectable:true,command:function (cmd,item) {
            $("#preview").text(item.name);
            record(cmd,item.index+" "+item.name);
        }});
    }
    function dimensions() {
        var sizes=$("#example").children().map(function () {
            return this.offsetWidth+"×"+this.offsetHeight;
        }).get();
        record("size",sizes.length ? sizes.join(", ") : page.clientWidth+"×"+page.clientHeight);
    }
    var disabled=false;
    function bindSettings() {
        if (el("project")) {
            el("project").value=draft;
            el("project").oninput=function () {draft=this.value;};
        }
        if (el("notify")) {
            el("notify").checked=checked;
            el("notify").onchange=function () {checked=this.checked;};
        }
        if (el("quality")) $("#quality").tie(quality,function (v) {quality=+v;});
        if (el("preset")) $("#preset").dropbox.options(["PNG","JPEG","WebP"],format,function (v) {format=v;});
        if (el("add") && el("disable")) {
            el("disable").checked=disabled;
            el("disable").onchange=function () {disabled=el("add").disabled=this.checked;};
        }
    }
    // The gallery indexes the internal .zut files but displays the public XML spelling.
    function tagName(key) {
        var aliases = {gridcol:"column",gridcell:"cell",gridrow:"row","editbox-readonly":'editbox multiline="true" readonly="true"',
            "menuitem":"menubox / item","menusep":"menubox / separator",
            "listitem":"listbox / item","dropitem":"dropbox / item"};
        return aliases[key] || key;
    }
    var layouts, layoutName="demo-settings";
    function show(target) {
        active=target.slice(7);
        tabs.select(target);
        var context=el("context");
        if (context) ZUI.tabstrip.page("sample-"+context.getAttribute("name"),context,t);
        [el("component"),el("hint")].forEach(function (node) {
            if (active==="all") node.setAttribute("hidden","");
            else node.removeAttribute("hidden");
        });
        $("#component").text(tagName(active));
        $("#hint").text(t("hint."+active));
        record("select",target,"tab");
        if (el("segDemo")) $("#segValue").text($segment("#segDemo").value());
        if (el("jobs")) grid();
        if (el("folders")) folders();
        if (active==="vsplitter") {
            var input=el("bottom-pane"), preview=el("top-pane");
            input.oninput=function () {preview.textContent=input.value || t("gallery.preview");};
            input.oninput();
        }
        if (active==="root") {
            var check=$("#root-check")[0];
            check.onchange=function () {
                var state=ZUI.resolve($("#sample-root"),"state",{checked:check.checked});
                $("#root-value").text("ZUI.resolve(root, 'state') = "+state);
                record("resolve",state);
            };
            check.onchange();
        }
        function selectLayout(name) {
            layoutName=name;
            layouts.select(name);
            bindSettings();
            ZUI.layout();
            record("select",name,"layout");
        }
        if (active==="all") {
            if (!layouts) layouts=$tabstrip("#layoutTabs").bind(
                el("layoutPreview"),t,selectLayout,{isolated:true});
            layouts.translate();
            selectLayout(layoutName);
            $("#actions").off("click.gallery").on("click.gallery",function () {
                $("#jobs").trigger("showmenu",[this]);
            });
        } else bindSettings();
        if (el("lines")) {
            var text=[];
            for (var i=1;i<=60;i++) text.push(i+"   "+t("g.preview")+" — Atlas.png");
            $("#lines").text(text.join("\n"));
        }
        if (el("add")) {
            el("add").disabled=disabled;
            el("add").onclick=function () {
                var name=draft.trim();
                if (!name) {selectLayout("demo-settings");el("project").focus();return;}
                var file=name+"."+format.toLowerCase();
                jobs.unshift({file:file,done:false});
                grid();
                el("jobs").scrollTop=0;
                $("#preview").text(t("g.added")+" "+file+" / "+quality+"%");
                if (checked) $("#status").text(t("g.added")+" "+file);
                record("add",file);
            };
        }
        if (el("counter")) {
            $("#counter").text(clicks);
            el("zero").onclick=function () {clicks=0; $("#counter").text(clicks);};
            el("disable").onchange=function () {el("run").disabled=this.checked;};
        }
        if (el("run")) el("run").onclick=function () {
            clicks++;
            if (el("counter")) $("#counter").text(clicks);
            $("#status").text(tagName(active)+"   /   "+clicks);
            record("update",clicks,"statusbar");
        };
        if (el("reset")) el("reset").onclick=function () {
            $("#ask").messagebox.show(t("g.resetAsk"),function (command) {
                record(command,null,"messagebox");
                if (command !== "accept") return;
                draft="Atlas"; quality=80; format="PNG"; checked=true; disabled=false;
                if (active==="all") show("sample-all");
            });
            record("open",t("g.resetAsk"));
        };
        ZUI.layout();
        if (/layout$/.test(active)) dimensions();
    }
    function filterTabs() {
        var query=el("filter").value.trim().toLowerCase();
        return tabs.filter(function (target,title) {
            return (title+" "+tagName(target.slice(7))).toLowerCase().indexOf(query)>=0;
        });
    }
    el("filter").oninput=filterTabs;
    el("clear-filter").onclick=function () {
        el("filter").value="";
        filterTabs();
        el("filter").focus();
    };
    el("filter").onkeydown=function (e) {
        if (e.keyCode===27) el("clear-filter").click();
        if (e.keyCode===13) {
            var first=filterTabs()[0];
            if (first) show(first);
        }
    };
    el("language").onclick=function () {ZionJS.call("demo.language",t("hello.next"));};
    ZionJS.on("languageChanged",function () {tabs.translate();show("sample-"+active);filterTabs();record("language",t("g.heading"),"window");});
    var info = ZionJS.call("host.info") || {};
    var themes = ["win98","winxp","modern"];
    if (info.theme) ui.theme(info.theme);
    $("#theme").on("click",function () {
        ui.theme(themes[(themes.indexOf(ui.theme())+1) % themes.length]);
        record("theme",ui.theme(),"window");
    });
    $("#status").text("ZionJS     /     WKE + LuaJIT     /     HTML cache: " + (info.cache || "memory"));
    console.info("Page ready:",document.title);
    ZionJS.log("info","Gallery ready: "+document.title,"gallary.js");
    page.addEventListener("mouseover",function (e) {
        if ((active==="tooltip" || active==="all") && e.target.hasAttribute("tooltip")) record("mouseover",e.target.title);
    },true);
    page.addEventListener("mouseout",function (e) {
        if ((active==="tooltip" || active==="all") && e.target.hasAttribute("tooltip")) record("mouseout",e.target.id);
    },true);
    ZUI.on("titlecommand",function (command) {record("click",command,"titlebar");});
    window.addEventListener("resize",function () {
        record("resize",window.innerWidth+"×"+window.innerHeight,"window");
        if (/layout$/.test(active)) dimensions();
    },false);
    show("sample-all");
    function verifyGallery() {
        var before=clicks, valid=true;
        function visit(name) {show("sample-"+name);}
        if (active!=="all" || !el("jobs") || !el("folders") || !el("quality")) return false;
        el("filter").value="gridbox";
        if (filterTabs().join()!=="sample-gridbox") return false;
        el("clear-filter").click();
        var targets=filterTabs();
        if (targets.length<2) return false;
        layouts.filter().forEach(function (name) {
            layouts.select(name);
            ZUI.layout();
            if (!el(name) || !el(name).offsetWidth || !el("jobs")) valid=false;
        });
        layouts.select("demo-settings");
        el("actions").click();
        $menubox("#menu").close();
        var count=jobs.length;
        el("add").click();
        if (jobs.length!==count+1 || !el("preview").textContent) return false;
        visit("pushbutton");
        el("run").click();
        targets.forEach(function (target) {
            show(target);
            if (!el(target) || !el(target).offsetWidth || el("events")!==log) valid=false;
        });
        visit("root");
        el("root-check").click();
        if (el("root-value").textContent.indexOf("true")<0) return false;
        visit("vsplitter");
        if (el("top-pane").offsetHeight!==150 || !el("bottom-pane").offsetHeight) return false;
        visit("checkbox");
        el("notify").click();
        visit("messagebox");
        el("reset").click();
        el("cancel-reset").click();
        visit("pushbutton");
        var history=log.textContent;
        el("clear").click();
        return valid && clicks===before+1 && !log.textContent &&
            ["pushbutton.click","checkbox.change","messagebox.cancel"].every(function (s) {return history.indexOf(s)>=0;});
    }

    ZionJS.on("verify",function () {
        // Run after this dispatch so the initial layout has completed.
        setTimeout(function () {
            var initial=ui.theme(), seen={};
            themes.forEach(function () {
                $("#theme")[0].click();
                seen[ui.theme()]=true;
            });
            var ok=info.answer===42 && info.pid>0 && window.innerWidth>0 &&
                el("theme").offsetWidth>0 && ui.theme()===initial &&
                themes.every(function (name) {return seen[name];}) && verifyGallery();
            ZionJS.call("demo.checked",{ok:!!ok});
        },0);
    });
});
