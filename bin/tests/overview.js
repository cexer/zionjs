ZionJS.ready(function () {
    function el(id) { return document.getElementById(id); }
    function t(id) { return ZT("g."+id); }
    var ui = ZUI, active = "studio", release, folder = 0, paneWidth = 175;
    var model = {name:"Atlas",format:"PNG",notify:true,quality:80};
    var jobs = ["Cover.png","Atlas.png","Poster.jpg","Preview.png","Banner.jpg","Icon.png"].map(function (file,i) {
        return {file:file,done:i<2};
    });
    var tabs = ui.tabStrip(el("tabs"), el("page"), ZT, show);
    var dialog = ZUI.messageBox();
    function action(cmd,item) {
        if (cmd === "remove") {
            dialog.show(t("confirm")+" "+item.file+"?",function (command) {
                if (command !== "accept") return;
                jobs.splice(jobs.indexOf(item),1);
                render();
            });
            return;
        }
        if (cmd === "copy") jobs.push({file:item.file,done:false});
        else item.done = !item.done;
        render();
    }
    function render() {
        jobs.forEach(function (j) {
            j.icon = el("brand").src;
            j.state = ZT(j.done ? "demo.done" : "demo.pending");
        });
        ui.rows(el("jobs"),jobs,{command:action, choose:action, selectable:true});
        ZUI.layout();
    }
    function settings() {
        el("project").value=model.name;
        el("project").oninput=function () { model.name=this.value; };
        el("notify").checked=model.notify;
        el("notify").onchange=function () { model.notify=this.checked; };
        ui.options(el("preset"),["PNG","JPEG","WebP"],model.format,function (v) { model.format=v; });
        ui.tie(el("quality"),model.quality,function (v) { model.quality=+v; });
        el("reset").onclick=function () {
            dialog.show(t("resetAsk"),function (command) {
                if (command !== "accept") return;
                model={name:"Atlas",format:"PNG",notify:true,quality:80};
                settings();
            });
        };
        el("add").onclick=function () {
            if (!model.name) { el("project").focus(); return; }
            var name=model.name+"."+model.format.toLowerCase();
            jobs.unshift({file:name,done:false});
            render();
            el("notes").textContent=t("added")+" "+name+"   /   "+model.quality+"%";
            if (model.notify) el("status").textContent=t("added")+" "+name;
        };
    }
    function panes() {
        var list=el("folders"), input=el("source");
        function preview() { el("result").textContent=input.value.toUpperCase(); }
        function select(i) { folder=i; input.value=t("folder"+i); preview(); }
        input.oninput=preview;
        function folders() {
            ui.rows(list,[0,1,2,3,4].map(function (i) { return {i:i,name:t("folder"+i)}; }), {
                selected:function (row) { return row.i===folder; },
                command:function (cmd,row) { select(row.i); folders(); }
            });
        }
        folders();
        select(folder);
        var checks=el("tiles").querySelectorAll("input");
        for (var i=0;i<checks.length;i++) checks[i].checked=i%3!==2;
        release=ui.splitter(el("split"),list,paneWidth,function (width) { paneWidth=width; });
    }
    function show(name) {
        if (release) { release(); release=null; }
        active=name;
        tabs.select(name);
        if (name==="studio") { settings(); render(); } else panes();
        ZUI.layout();
    }
    el("language").onclick=function () { ZionJS.call("demo.language",ZT("hello.next")); };
    ZionJS.on("languageChanged",function () { tabs.translate(); show(active); });
    show(active);
    // Trigger the tooltip timer without moving the desktop pointer.
    ZionJS.on("demo.hover",function () {
        var target=el("add"), r=target.getBoundingClientRect();
        var event=document.createEvent("MouseEvents");
        event.initMouseEvent("mousemove",true,true,window,0,0,0,
            Math.round(r.left+20),Math.round(r.top+8),false,false,false,false,0,null);
        target.dispatchEvent(event);
    });
    window.verifyDemo=function () {
        var before=jobs.length;
        el("add").click();
        if (jobs.length!==before+1 || el("jobs").querySelector("tbody img").src.indexOf("data:image/png;base64,")!==0) return false;
        show("panes");
        var ok=el("folders").querySelectorAll("button").length===5 &&
            el("pair").children[0].offsetWidth>0 && el("tiles").querySelectorAll("input").length===6;
        show("studio");
        return ok && el("preset").value===model.format;
    };
});
