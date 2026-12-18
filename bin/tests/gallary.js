ZionJS.ready(function () {
    "use strict";
    function el(id) { return document.getElementById(id); }
    var ui = ZUI, t = ZT, strip = el("tabs"), page = el("page");
    var log = el("events"), lines = [], sequence = 0, active, release, splitWidth = 150;
    var tabs = $(strip).tabStrip($(page), t, show, {isolated:true}), dialog = $("#ask").messageBox(t);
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
                if (node.tagName==="SELECT") detail+=" ["+node.selectedIndex+"]";
            }
            if (type==="scroll") detail+=" y="+node.scrollTop;
            if (active==="attributes" && type==="click") {
                ["name","height","tooltip","placeholder"].forEach(function (key) {
                    if (node.hasAttribute(key)) detail+=" "+key+"="+node.getAttribute(key);
                });
            }
            record(type,detail);
        },true);
    });
    function grid() {
        if (el("actions")) el("actions").disabled=!jobs.length;
        jobs.forEach(function (item) {
            item.icon=el("brand").src;
            item.state=t(item.done ? "demo.done" : "demo.pending");
        });
        function command(cmd,item) {
            record("command",cmd+" "+item.file);
            if (cmd==="remove") {
                dialog.show(t("g.confirm")+" "+item.file+"?",function () {
                    jobs.splice(jobs.indexOf(item),1);
                    grid();
                });
                return;
            }
            if (cmd==="copy") jobs.push({file:item.file,done:false});
            else item.done=!item.done;
            grid();
        }
        ui.rows(el("jobs"),jobs,{
            selectable:true,command:command,choose:command,
            onColumnResize:function (_,widths) {record("resize",widths);},
            decorate:function (row,item) {
                row.addEventListener("click",function (e) {
                    var cell=e.target;
                    while (cell!==row && cell.tagName!=="TD") cell=cell.parentNode;
                    if (cell!==row) record("select",(row.sectionRowIndex+1)+" / "+
                        (cell.getAttribute("field") || "action")+" / "+item.file+" / "+cell.textContent);
                },true);
            }
        });
    }
    function folders() {
        var rows=[0,1,2,3,4].map(function (i) {return {index:i,name:t("g.folder"+i)};});
        ui.rows(el("folders"),rows,{selectable:true,command:function (cmd,item) {
            el("preview").textContent=item.name;
            record(cmd,item.index+" "+item.name);
        }});
        if (el("split")) release=$("#split").splitter($("#folders"),splitWidth,function (width) {
            splitWidth=width;
            record("resize",width+" px");
        });
    }
    function dimensions() {
        var layout=page.querySelector("[axis],[vfl]");
        if (!layout) return;
        var sample=layout.firstElementChild;
        var sizes=Array.prototype.map.call(sample.children,function (child) {
            return child.offsetWidth+"×"+child.offsetHeight;
        });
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
        if (el("preset")) $("#preset").options(["PNG","JPEG","WebP"],format,function (v) {format=v;});
        if (el("add") && el("disable")) {
            el("disable").checked=disabled;
            el("disable").onchange=function () {disabled=el("add").disabled=this.checked;};
        }
    }
    // The gallery indexes the internal .zut files but displays the public XML spelling.
    function tagName(key) {
        var aliases = {button:"pushbutton",label:"static",check:"checkbox",input:"editbox",
            textbox:'editbox multiline="true" readonly="true"',select:"dropbox",grid:"gridbox",
            confirm:"messagebox",image:"imagebox",menu:"menubox",menuitem:"menubox / item",
            menusep:"menubox / separator",listitem:"listbox / item",option:"dropbox / item"};
        return aliases[key] || key;
    }
    function show(target) {
        if (release) {release(); release=null;}
        ui.closeMenu();
        dialog.dismiss();
        active=target.slice(7);
        var selected=tabs.select(target);
        var context=el("context");
        if (context) ZionJS._page("sample-"+context.getAttribute("name"),context,t);
        [el("component"),el("hint")].forEach(function (node) {
            if (active==="all") node.setAttribute("hidden","");
            else node.removeAttribute("hidden");
        });
        el("component").textContent=tagName(active);
        el("hint").textContent=t("hint."+active);
        record("select",target,"tab");
        if (el("jobs")) grid();
        if (el("folders")) folders();
        var layouts;
        function selectLayout(name) {
            selected._layoutName=name;
            layouts.select(name);
            bindSettings();
            ZUI.layout();
            record("select",name,"layout");
        }
        if (active==="all") {
            layouts=selected._layouts || (selected._layouts=ui.tabStrip(el("layoutTabs"),
                el("layoutPreview"),t,selectLayout,{isolated:true}));
            layouts.translate();
            selectLayout(selected._layoutName || "demo-settings");
            el("actions").onclick=function () {
                var row=el("jobs").querySelector("tbody tr.selected") || el("jobs").querySelector("tbody tr");
                if (!row || !row.oncontextmenu) return;
                var bounds=this.getBoundingClientRect(), event=document.createEvent("MouseEvents");
                event.initMouseEvent("contextmenu",true,true,window,1,0,0,
                    Math.round(bounds.left),Math.round(bounds.bottom),false,false,false,false,2,null);
                row.dispatchEvent(event);
            };
        } else bindSettings();
        if (el("lines")) {
            var text=[];
            for (var i=1;i<=60;i++) text.push(i+"   "+t("g.preview")+" — Atlas.png");
            el("lines").textContent=text.join("\n");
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
                el("preview").textContent=t("g.added")+" "+file+" / "+quality+"%";
                if (checked) el("status").textContent=t("g.added")+" "+file;
                record("add",file);
            };
        }
        if (el("counter")) {
            el("counter").textContent=clicks;
            el("zero").onclick=function () {clicks=0; el("counter").textContent=clicks;};
            el("disable").onchange=function () {el("run").disabled=this.checked;};
        }
        if (el("run")) el("run").onclick=function () {
            clicks++;
            if (el("counter")) el("counter").textContent=clicks;
            el("status").textContent=tagName(active)+"   /   "+clicks;
            record("update",clicks,"statusbar");
        };
        if (el("reset")) el("reset").onclick=function () {
            dialog.show(t("g.resetAsk"),function () {
                draft="Atlas"; quality=80; format="PNG"; checked=true; disabled=false;
                if (active==="all") show("sample-all");
            });
            record("open",t("g.resetAsk"));
        };
        ZUI.layout();
        if (/layout$/.test(active)) dimensions();
    }
    el("ask").addEventListener("click",function (e) {
        var cmd=e.target.getAttribute("invoke");
        if (cmd) record(cmd,null,"confirm");
    },true);
    document.addEventListener("keydown",function (e) {
        if (e.keyCode===27 && !el("ask").hasAttribute("hidden")) record("cancel","Esc","confirm");
    },true);
    function filterTabs() {
        var query=el("filter").value.trim().toLowerCase();
        Array.prototype.forEach.call(strip.children,function (tab) {
            var name=tagName(tab.getAttribute("page").slice(7));
            if ((tab.textContent+" "+name).toLowerCase().indexOf(query)<0) tab.setAttribute("hidden","");
            else tab.removeAttribute("hidden");
        });
        strip.scrollTop=0;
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
            var first=strip.querySelector("button:not([hidden])");
            if (first) first.click();
        }
    };
    strip.onkeydown=function (e) {
        if (e.keyCode!==38 && e.keyCode!==40) return;
        e.preventDefault();
        var next=e.keyCode===38 ? e.target.previousElementSibling : e.target.nextElementSibling;
        while (next && next.hasAttribute("hidden")) next=e.keyCode===38 ? next.previousElementSibling : next.nextElementSibling;
        if (next) {next.focus(); next.click();}
    };
    el("language").onclick=function () {ZionJS.call("demo.language",t("hello.next"));};
    ZionJS.on("languageChanged",function () {tabs.translate();show("sample-"+active);filterTabs();record("language",t("g.heading"),"window");});
    // Read the applied theme after the button handler, not before it.
    document.addEventListener("click",function (e) {
        if (e.target === el("theme")) record("theme",document.body.className,"window");
    },false);
    page.addEventListener("mouseover",function (e) {
        if ((active==="tooltip" || active==="all") && e.target.hasAttribute("tooltip")) record("mouseover",e.target.title);
    },true);
    page.addEventListener("mouseout",function (e) {
        if ((active==="tooltip" || active==="all") && e.target.hasAttribute("tooltip")) record("mouseout",e.target.id);
    },true);
    el("controls").addEventListener("click",function (e) {
        record("click",e.target.id || e.target.parentNode.id,"titlebar");
    },true);
    window.addEventListener("resize",function () {
        record("resize",window.innerWidth+"×"+window.innerHeight,"window");
        if (/layout$/.test(active)) dimensions();
    },false);
    show("sample-all");
    window.verifyDemo=function () {
        var before=clicks, valid=true;
        function visit(name) {el("tab-sample-"+name).click();}
        if (active!=="all" || !el("jobs") || !el("folders") || !el("quality")) return false;
        el("filter").value="gridbox";
        el("filter").oninput();
        if (strip.querySelectorAll("button:not([hidden])").length!==1 ||
            el("tab-sample-grid").hasAttribute("hidden")) return false;
        el("clear-filter").click();
        if (strip.querySelector("[hidden]")) return false;
        var items=el("layoutTabs").children;
        for (var i=1;i<items.length;i++) {
            items[i].click();
            var panel=el("layoutPreview").firstElementChild;
            if (!panel.offsetWidth || panel.id!==items[i].getAttribute("page") || !el("jobs")) return false;
        }
        items[0].click();
        el("actions").click();
        if (el("menu").querySelectorAll("button").length!==3) return false;
        ui.closeMenu();
        var count=jobs.length;
        el("add").click();
        if (jobs.length!==count+1 || !el("preview").textContent) return false;
        visit("button");
        el("run").click();
        Array.prototype.forEach.call(strip.children,function (tab) {
            tab.click();
            if (!page.firstElementChild || !page.firstElementChild.offsetWidth || el("events")!==log) valid=false;
            if (el("jobs") && !el("jobs").querySelector("tbody img").src.match(/^data:image/)) valid=false;
            if (el("folders") && el("folders").querySelectorAll("button").length!==5) valid=false;
        });
        visit("check");
        el("notify").click();
        visit("confirm");
        el("reset").click();
        el("ask").querySelector('[invoke="cancel"]').click();
        visit("button");
        var history=log.textContent;
        el("clear").click();
        return valid && clicks===before+1 && !log.textContent &&
            ["button.click","check.change","confirm.cancel"].every(function (s) {return history.indexOf(s)>=0;});
    };
});
