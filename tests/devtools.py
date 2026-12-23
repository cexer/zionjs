"""Verify per-window instrumentation on hidden WKE views. No desktop input."""
import ctypes as c
import json
import os
from pathlib import Path
import sys
import tempfile
import threading

root = Path(__file__).resolve().parents[1]
home = root / "bin"
ptr, string = c.c_void_p, c.c_char_p
Callback = c.CFUNCTYPE(ptr, ptr, string, string, ptr)


class Options(c.Structure):
    _fields_ = [("size", c.c_uint32), ("entry", string), ("callback", Callback),
                ("opaque", ptr), ("console", ptr), ("preview", c.c_int32)]


with os.add_dll_directory(str(home)):
    z = c.CDLL(str(home / "zionjs.dll"))
    w = c.CDLL(str(home / "wke.dll"))

for lib, name, result, args in [
    (z, "zionjsCreateWindow", ptr, [c.POINTER(Options)]),
    (z, "zionjsDestroyWindow", c.c_int, [ptr]),
    (z, "zionjsGetWebView", ptr, [ptr]),
    (z, "zionjsGetCacheState", string, [ptr]),
    (z, "zionjsEnableDevTools", None, [c.c_int]),
    (z, "zionjsIsDevToolsEnabled", c.c_int, []),
    (z, "zionjsOpenDevTools", c.c_int, [ptr]),
    (z, "zionjsGetLastError", string, []),
    (z, "zionjsLoadTranslateTable", c.c_int, [string]),
    (w, "wkeRunJS", c.c_longlong, [ptr, string]),
    (w, "wkeGlobalExec", ptr, [ptr]),
    (w, "wkeJSToTempString", string, [ptr, c.c_longlong]),
]:
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args

replies = {}
calls = []


@Callback
def respond(window, method, args, context):
    calls.append(method)
    result = replies.get(method)
    return c.addressof(result) if result else None


def create(path, preview=True):
    opts = Options(c.sizeof(Options), str(path).encode(), respond, None, None, preview)
    handle = z.zionjsCreateWindow(c.byref(opts))
    assert handle, z.zionjsGetLastError()
    return handle


def pump():
    timer = threading.Timer(.22, z.zionjsQuitLoop)
    timer.start()
    try:
        assert z.zionjsRunLoop() == 0, z.zionjsGetLastError()
    finally:
        timer.join()


def evaluate(handle, code):
    view = z.zionjsGetWebView(handle)
    value = w.wkeRunJS(view, code.encode())
    return w.wkeJSToTempString(w.wkeGlobalExec(view), value).decode()


def test_gate():
    assert z.zionjsIsDevToolsEnabled() == 0
    with tempfile.TemporaryDirectory(dir=home) as tmp:
        file = Path(tmp) / "app.xml"
        file.write_text('<window><div id="group"><pushbutton id="ok" command="test">OK</pushbutton></div></window>')
        path = file.relative_to(home)
        normal = create(path, False)
        cache = file.with_suffix(".html")
        snapshot = cache.read_bytes()
        z.zionjsEnableDevTools(1)
        assert z.zionjsIsDevToolsEnabled() == 1
        debug = create(path, False)
        z.zionjsEnableDevTools(0)
        again = create(path, False)
        pump()
        assert snapshot == cache.read_bytes() and b"data-z-source" not in snapshot
        assert z.zionjsGetCacheState(debug) == b"memory"
        assert z.zionjsGetCacheState(again) == b"hit"
        assert not z.zionjsOpenDevTools(None)
        for win in [normal, again]:
            assert not z.zionjsOpenDevTools(win)
            assert b"Enable DevTools" in z.zionjsGetLastError()
            assert evaluate(win, "typeof window.ZionDevTools") == "undefined"
            assert evaluate(win, "$('[data-z-source]').length===0") == "true"
            assert evaluate(win, "$('style').text().indexOf('data-z-sheet')===-1") == "true"
            assert evaluate(win, "typeof $('#ok')[0]._zionLayoutRules") == "undefined"
        assert evaluate(debug, "$('#group').attr('data-z-source')") == "2"
        assert evaluate(debug, "$('#ok').attr('data-z-source')") == "3"
        evaluate(debug, "ZionDevTools.drain();$('#ok')[0].click()")
        batch = json.loads(evaluate(debug, "ZionDevTools.drain()"))
        assert any(row[2] == "command" and row[4] == "test" for row in batch["events"]), batch
        evaluate(debug, "ZUI.notify($('#ok')[0],'sample',{action:'custom'})")
        custom = json.loads(evaluate(debug, "ZionDevTools.drain()"))
        assert [row[2] for row in custom["events"]].count("sample")==1, custom
        for win in (normal, debug, again):
            assert z.zionjsDestroyWindow(win)
    print("Gate, cache isolation, XML mapping and command trace passed")


def test_component_roots():
    import shutil
    with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
        folder=Path(tmp)
        catalogue=folder/"zionjs/components"
        shutil.copytree(home/"zionjs/components",catalogue)
        (catalogue/"origin.zut").write_text(
            '<zui><style for="origin" src="origin.css"/><script for="origin" src="origin.js"/>'
            '<template name="origin"><b id="origin">XML</b></template></zui>')
        (catalogue/"origin.css").write_text("#origin { color:rgb(12,34,56); }")
        (catalogue/"origin.js").write_text("window.originTest=42;")
        file=folder/"preview.xml"
        file.write_text("<window><origin/></window>")
        win=create(file)
        try:
            pump()
            assert evaluate(win,"$('#origin').text()+' '+originTest+' '+$('#origin').css('color')")=="XML 42 rgb(12, 34, 56)"
        finally:
            z.zionjsDestroyWindow(win)
        print("XML-local standard templates, scripts and styles passed")


def test_statusbar():
    with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
        entry=Path(tmp)/"status.xml"
        entry.write_text("""<window><vlayout>
          <panel id="host"><statusbar id="bar" fill="true">Ready</statusbar></panel>
          <statusbar id="normal" fill="false" height="auto">Normal</statusbar>
        </vlayout></window>""")
        win=create(entry)
        try:
            pump()
            for theme in ("win98","winxp","modern"):
                evaluate(win,"ZUI.theme('%s');ZUI.layout()" % theme)
                assert evaluate(win,"""(function () {
                    var host=$("#host")[0].getBoundingClientRect();
                    var bar=$("#bar")[0].getBoundingClientRect();
                    var normal=$("#normal")[0].getBoundingClientRect();
                    return bar.width>0 && bar.height>0 && bar.left===host.left &&
                        bar.right===host.right && bar.bottom===host.bottom &&
                        normal.top===host.bottom && normal.height===bar.height;
                })()""")=="true", theme
        finally:
            z.zionjsDestroyWindow(win)
        print("Status bar placement and theme heights passed")


def test_plain_template():
    with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
        folder = Path(tmp)
        (folder/"components").mkdir()
        (folder/"other").mkdir()
        (folder/"other/card.zut").write_text("Unrelated window, must not load")
        (folder/"sibling.zut").write_text(
            '<zui><template name="sibling"><aside>Local</aside></template></zui>')
        (folder/"components/card.zut").write_text(
            '<zui><template name="card"><section><b>#{title}</b></section></template></zui>')
        file = folder/"sample.xml"
        file.write_text('<window>\n  <card title="Plain template"/><sibling/>\n</window>')
        z.zionjsEnableDevTools(1)
        win = create(file)
        z.zionjsEnableDevTools(0)
        pump()
        evaluate(win, """ZionDevTools.pick(true);
            var hit=document.createEvent('MouseEvents');
            hit.initEvent('click',true,true);
            $('section b')[0].dispatchEvent(hit);""")
        data = json.loads(evaluate(win, "ZionDevTools.drain()"))["selection"]
        assert data["source"] == 2 and data["template"] == "components/card.zut", data
        assert "Plain template" in data["html"]
        assert evaluate(win,"$('aside').attr('data-z-template')")=="sibling.zut"
        assert z.zionjsDestroyWindow(win)
    print("Unannotated application template and nested HTML selection passed")


def check_dividers(panel, js):
    # Only dispatch to this hidden view. No system cursor movement.
    view=z.zionjsGetWebView(panel)
    w.wkeFireMouseEvent.argtypes=[ptr,c.c_uint,c.c_int,c.c_int,c.c_uint]
    w.wkeFireMouseEvent.restype=c.c_bool
    w.wkeResize.argtypes=[ptr,c.c_int,c.c_int]
    w.wkeResize.restype=None
    def sizes():
        return json.loads(js("""JSON.stringify(['outline','details','properties','panes','stream'].map(function(k,i){
            var r=document.getElementById(k).getBoundingClientRect();
            return i<3?r.width:r.height;}))"""))
    def drag(key,dx,dy):
        left,top,width,height=json.loads(js("""JSON.stringify((function(){
            var r=$('#%s')[0].getBoundingClientRect();return [r.left,r.top,r.width,r.height];})())"""%key))
        x,y=round(left+width/2),round(top+height/2)
        for m,a,b,f in [(512,0,0,0),(513,0,0,1),(512,dx//2,dy//2,1),(512,dx,dy,1),(514,dx,dy,0)]:
            w.wkeFireMouseEvent(view,m,x+a,y+b,f)
        pump()
    def delta(key,dx,dy,expected):
        initial=sizes()
        drag(key,dx,dy)
        after=sizes()
        assert [a-b for a,b in zip(after,initial)]==expected,(key,initial,after)
    for theme in ("win98","winxp","modern"):
        js("$('#toolTheme').val('%s')[0].onchange()" % theme)
        pump()
        delta("treeSplit",20,4,[20,-20,0,0,0])
        delta("propertySplit",-22,5,[0,-22,22,0,0])
        delta("streamSplit",3,-30,[0,0,0,-30,30])
        saved=sizes()
        js("$('#consoleTab').click();$('#rulesTab').click();$('#propertyLabel').click();$('#eventTab').click()")
        pump()
        assert sizes()==saved,(sizes(),saved)
    for key in ["propertySplit","treeSplit","streamSplit"]:
        drag(key,1200,1200)
    w.wkeResize(view,890,620)
    pump()
    small=sizes()
    assert all(a>=b for a,b in zip(small,[188,280,264,275,155])),small
    assert sum(small[:3])+8==int(js("$('#workspace')[0].clientWidth")),small
    assert sum(small[3:])+4==int(js("$('#workspace')[0].clientHeight")),small
    for key in ["treeSplit","propertySplit","streamSplit"]:
        drag(key,-1200,-1200)
    assert sizes()[0:2]==[188,280] and sizes()[3]==275,sizes()
    print("Three dividers, both axes, tab retention, minimum window and limits passed",small)

    def panes():
        return json.loads(js("""JSON.stringify(['debugFiles','debugCode','debugInfo',
            'stackPane','localsPane','stopsPane'].map(function(id,i){
                var r=$('#'+id)[0].getBoundingClientRect();
                return i<3?r.width:r.height;}))"""))
    w.wkeResize(view,1080,770)
    js("$('#sources').click()")
    pump()
    for theme in ("win98","winxp","modern"):
        js("$('#toolTheme').val('%s')[0].onchange()" % theme)
        pump()
        for key, dx, dy, expected in [
            ("fileSplit",8,0,[8,-8,0,0,0,0]),
            ("infoSplit",-9,0,[0,-9,9,0,0,0]),
            ("stackSplit",0,10,[0,0,0,10,-10,0]),
            ("stopsSplit",0,-9,[0,0,0,0,-9,9])
        ]:
            before=panes()
            drag(key,dx,dy)
            assert [a-b for a,b in zip(panes(),before)]==expected,(key,before,panes())
        saved=panes()
        js("$('#elements').click();$('#sources').click()")
        pump()
        assert panes()==saved
    w.wkeResize(view,890,620)
    pump()
    for key in ("infoSplit","fileSplit","stopsSplit","stackSplit"):
        drag(key,1200,1200)
    compact=panes()
    assert all(a>=b for a,b in zip(compact,[140,300,212,76,144,90])),compact
    assert sum(compact[:3])+8==int(js("$('#sourceWorkspace')[0].clientWidth")),compact
    assert sum(compact[3:])+8==int(js("$('#sourceWorkspace')[0].clientHeight")),compact
    js("$('#elements').click()")
    print("Four Sources dividers, view switching and limits passed",compact)



def test_inspector():
    import xml.etree.ElementTree as ET
    ui = home/"zionjs/devtools"
    supported = {"window","script","panel","hlayout","vlayout","hsplitter","vsplitter","statusbar"}
    supported.update({"static","toolbar","segment","pushbutton","editbox","dropbox","checkbox",
                      "tabstrip","tab","tablayout","listbox","item","tip"})
    assert not list(ui.rglob("*.zut")) and not list(ui.rglob("*.css"))
    page = ET.parse(ui/"inspector.xml")
    assert all(el.tag in supported and
               not {"style","class"}.intersection(el.attrib) for el in page.iter())
    assert not (ui/"inspector.css").exists()
    code = "\n".join(path.read_text(encoding="utf8") for path in ui.glob("*.js"))
    assert not any(word in code for word in (".css(", ".zui-", ".style.", ".addClass(", ".toggleClass(", "createElement","createTextNode","innerHTML","appendChild","$("+chr(34)+"<"))
    replies.pop(b"settings",None)
    preview=create(ui/"inspector.xml")
    try:
        pump()
        assert evaluate(preview,"$('#status').text().indexOf('F12')>=0 && $('#open').prop('disabled')")=="true"
        before=calls.count(b"debug.start")
        evaluate(preview,"$('#sources').click()")
        assert evaluate(preview,"$('#debugger').is(':visible') && $('#debugPause').prop('disabled')")=="true"
        assert calls.count(b"debug.start")==before
    finally:
        z.zionjsDestroyWindow(preview)
    replies[b"settings"] = c.create_string_buffer(b'{"os":"zh_CN","themes":["modern","win98","winxp"]}')
    replies[b"source"] = c.create_string_buffer(b'"<example height=\\"auto\\"/>"')
    replies[b"attributes"] = c.create_string_buffer(b'{"height":"auto","width":"50%"}')
    panel = create(home/"zionjs/devtools/inspector.xml")
    pump()
    def js(code):
        return evaluate(panel,code)
    assert js("ZUI.theme()") == "win98"
    assert js("$('#toolLang').val()") == "zh_CN"
    assert js("$('#sources').text()") == "源码"
    assert js("$('#propertyTabs .zui-tab').length===3 && $('#logTabs .zui-tab').length===2")=="true"
    assert js("$('#propertyView:visible,#eventPage:visible').length===2")=="true"
    js("""window.sendTest=function(key,data){__zionjsEvent(key,JSON.stringify(data));};
        sendTest("document",{file:"demo.xml",nodes:[[0,1,"window"],[1,2,"example"]]});""")
    js("$('#tree .zui-listitem').last().trigger('mouseover')")
    assert calls[-1] == b"hover", calls[-4:]
    js("$('#tree .zui-listitem').last().click()")
    assert b"inspect" in calls
    js("""sendTest('batch',{picking:false,events:[],selection:{
        instance:7,source:2,template:"components/sample.zut",target:"example",path:"body",rect:[5,10,90,100],
        values:{width:90,height:100,x:5,y:10,id:"example"},html:"<div></div>",
        model:{margin:[1,2,3,4],border:[1,1,1,1],padding:[2,2,2,2],content:[84,94]}}});""")
    assert js("$('#values .zui-listitem').eq(2).children('[field]').map(function(){return this.textContent;}).get().join('|')")=="height|auto|—|100"
    assert js("$('#model [surface]').length===3 && $('#margin-top').text()==='1' && $('#padding-right').text()==='2'")=="true"
    assert js("$('#dimensions')[0].offsetWidth>100 && $('#dimensions').text()==='84 × 94'")=="true"
    assert js("$('#tree,#values,#events,#console,#styleRows,#computedRows').filter('.zui-listbox').length===6")=="true"
    js("$('#values .editable').first().trigger('dblclick');$('#editValue').val('67').trigger('input')")
    pump()
    assert b"edit" in calls and js("$('#editing:visible').length===1")=="true"
    assert js("""(function(){
        var cell=$("#values .editable").first()[0], field=$("#editValue")[0];
        return field.parentNode===cell && document.activeElement===field &&
            getComputedStyle(cell,null).cursor==="default" && getComputedStyle(field,null).cursor==="text" &&
            getComputedStyle($("#values [field=name]")[0],null).cursor==="default";
    })()""")=="true"
    assert js("""(function(){
        var field=$("#editValue")[0];
        field.setSelectionRange(1,1);
        $("#values").listbox.update(1,{name:"width",declared:"10",current:74,rule:"fill"});
        return document.activeElement===field && field.selectionStart===1 && field.value==="67";
    })()""")=="true"
    js("$('#values .editable').last().trigger('dblclick')")
    assert js("$('#values #editValue').length===1 && document.activeElement.id==='editValue'")=="true"
    js("$('#editValue').trigger($.Event('keydown',{which:27}))")
    assert js("$('#editing #editValue').length===1 && !$('#editing').is(':visible')")=="true"
    js("$('#values .editable').first().trigger('dblclick');$('#cancelEdit').click()")
    assert js("""(function(){
        var box=$("#events").listbox;
        box.rows([{text:"one"}]);
        var first=$("#events")[0].firstElementChild;
        box.append([{text:"two"}],{limit:2});
        if (first!==$("#events")[0].firstElementChild) return false;
        box.append([{text:"three"}],{limit:2});
        return $("#events").children().length===2 && $("#events").text().indexOf("one")===-1;
    })()""")=="true"
    js("$('#values [field=current]').eq(4).trigger('dblclick')")
    assert js("$('#values #editValue').val()")=="10"
    js("$('#editValue').val('28').trigger('input');$('#find').focus()")
    assert js("$('#editing #editValue').length===1 && !$('#editing').is(':visible')")=="true"
    print("Inline list editing, coordinates, blur, caret, cursor, cancel and bounded append passed")
    js("""$('#rulesTab').click();sendTest('styles',{mode:'rules',target:'example',items:[
        {selector:'.example',file:'demo.css',properties:[['height','20px','important'],['width','30px','']]}]})""")
    assert "height: 20px !important;" in js("$('#styleRows').text()")
    js("$('#styleRows .editable').first().trigger('dblclick')")
    assert js("$('#styleRows #editValue').val()")=="20px !important"
    js("$('#editValue').val('13px').trigger('input');$('#styleFilter').focus()")
    assert js("$('#editing #editValue').length===1")=="true"
    js("$('#styleFilter').val('width').trigger('input')")
    assert "height" not in js("$('#styleRows').text()")
    js("""$('#computedTab').click();sendTest('styles',{mode:'computed',target:'example',items:[['width','90px','']]})""")
    assert js("$('#computedRows').text()") == "width: 90px;"
    js("$('#computedRows .editable').first().trigger('dblclick')")
    assert js("$('#computedRows #editValue').val()")=="90px"
    js("""$('#editValue').val("112px").trigger("input");
        sendTest('styles',{mode:'computed',target:'example',items:[['width','112px','']]});""")
    assert js("document.activeElement===$('#computedRows #editValue')[0]")=="true"
    js("$('#editValue').trigger($.Event('keydown',{which:27}))")
    assert js("$('#editing #editValue').length===1")=="true"
    js("$('#propertyLabel').click()")
    assert js("$('#location').text()")=="demo.xml:2"
    js("$('#location').click();$('#template').click()")
    assert calls.count(b"openSource") == 2
    for lang in ("en_US","zh_CN"):
        js("$('#toolLang').val('%s')[0].onchange()" % lang)
        assert js("$('#consoleTab').text()")==("Console" if lang=="en_US" else "控制台")
        for theme in ("modern","winxp","win98"):
            js("$('#toolTheme').val('%s')[0].onchange()" % theme)
            pump()
            bounds=json.loads(js("""JSON.stringify(['find','filter'].map(function(id) {
                var e=document.getElementById(id),r=e.getBoundingClientRect(), p=e.parentNode.getBoundingClientRect();
                return [r.top-p.top,p.bottom-r.bottom];
            }))"""))
            print(lang,theme,"filter gaps",bounds)
            assert all(min(gap)>=4 and abs(gap[0]-gap[1]) <= 1 for gap in bounds), bounds
            assert js("ZUI.theme()")==theme
    js("$('#previewTheme').val('modern')[0].onchange();$('#previewLang').val('en_US')[0].onchange()")
    assert b"theme" in calls and b"language" in calls
    js("$('#consoleTab').click();$('#command').val('1+2');$('#run').click()")
    assert b"execute" in calls
    js("sendTest('console',[{kind:'result',text:'3'}])")
    assert '3' in js("$('#console').text()")
    assert js("typeof window.__zionjsError")=="undefined",js('window.__zionjsError')
    check_dividers(panel,js)
    for lang in ("en_US","zh_CN"):
        js("$('#toolLang').val('%s')[0].onchange()" % lang)
        for theme in ("win98","winxp","modern"):
            js("$('#toolTheme').val('%s')[0].onchange()" % theme)
            pump()
            gaps=json.loads(js("""JSON.stringify((function(){
                function rect(s){return $(s)[0].getBoundingClientRect();}
                return [rect('#watch').left-rect('#reload').right,
                        rect('.zui-checkbox').right-rect('#choices').left];
            })())"""))
            assert js("""(function () {
                var items=$("#navigation").children(), a=items[0], b=items[1];
                var left=getComputedStyle(a,null), right=getComputedStyle(b,null);
                return a.getBoundingClientRect().right-b.getBoundingClientRect().left===1 &&
                    parseFloat(left.borderTopLeftRadius)>0 && parseFloat(left.borderBottomLeftRadius)>0 &&
                    parseFloat(right.borderTopRightRadius)>0 && parseFloat(right.borderBottomRightRadius)>0 &&
                    left.borderTopRightRadius==="0px" && left.borderBottomRightRadius==="0px" &&
                    right.borderTopLeftRadius==="0px" && right.borderBottomLeftRadius==="0px";
            })()""")=="true", (lang,theme)
            print(lang,theme,"toolbar",gaps)
            assert gaps[0]>=8 and gaps[1]<0,gaps
    js("""window.hot=function(code,shift,ctrl,alt){
        var e=document.createEvent('Events');
        e.initEvent('keydown',true,true);
        e.keyCode=code;e.shiftKey=shift;e.ctrlKey=ctrl;e.altKey=alt;
        document.dispatchEvent(e);
    }""")
    before=calls.count(b"reload")
    js("hot(82,false,true,false);hot(82,true,true,false);hot(82,false,false,false)")
    assert calls.count(b"reload")==before+1
    js("hot(123)")
    assert calls[-1]==b"debug.start", calls[-5:]
    assert js("$('#debugCode')[0].offsetLeft-$('#debugFiles')[0].offsetWidth") in ("4","5","3")
    replies[b"debug.file"]=c.create_string_buffer(b'"sample"')
    js("""sendTest("debug.files",{files:["$xml"],xml:"demo.xml",path:"demo.xml",lua:{}});
        hot(82,false,true,false);
        window.pressed=[];
        $("#debugActions button").on("click",function(){pressed.push(this.id);});
        hot(19,false,true,true); hot(120,true,true);
        sendTest("debug.lua",[{name:"f",file:"$xml",line:1,level:0,locals:[{key:"sample",info:{type:"number",text:"5",editable:true}}]},
                              {name:"caller",file:"$xml",line:1,level:2,locals:[]}]);""")
    replies[b"debug.variable"]=c.create_string_buffer(b'{"text":"5","type":"number","editable":true}')
    def hover_variable():
        x,y=json.loads(js("""var r=$('#sourceLines [field=code]')[0].getBoundingClientRect();
            JSON.stringify([Math.round(r.left+9),Math.round(r.top+8)])"""))
        for pos in (x+6,x):
            w.wkeFireMouseEvent(z.zionjsGetWebView(panel),512,pos,y,0)
        for _ in range(3):
            pump()  # Allow the normal 450ms tooltip timer to fire as well.
        assert js("$('#variableTip:visible').length")=="1"
        assert js("$('#variableName').text()+$('#variablePreview').text()")=="sample= 5"
        assert js("$('#variableValue:visible,#variableApply:visible,[role=tooltip]:visible').length")=="0"
        assert js("$('#variableEdit:visible').length")=="1"
    hover_variable()
    reads=calls.count(b"debug.variable")
    js("$('#variableEdit').click()")
    assert js("$('#variableValue:visible').val()")=="5"
    js("$('#variableValue').val('bad');$('#variableApply').click()")
    assert js("$('#variableTip').hasClass('invalid')")=="true"
    js("$('#variableValue').trigger($.Event('keydown',{which:27}))")
    assert js("$('#variableTip').is('[hidden]')")=="true"
    assert calls.count(b"debug.variable")==reads
    hover_variable()
    js("$('#debugStack .zui-listitem').last().click()")
    assert js("$('#variableTip').is('[hidden]')")=="true"
    print("Exclusive read-only tip, pencil, invalid number, Escape and frame change passed")
    replies[b"debug.variable"]=c.create_string_buffer(json.dumps([
        {"key":"add","info":{"type":"function","text":"function","editable":False}},
        {"key":"extra","info":{"type":"number","text":"8","editable":True}}
    ]).encode())
    js("""sendTest("debug.lua",[{name:"f",file:"$xml",line:1,level:0,
            locals:[{key:"item",info:{type:"table",text:"table",editable:false}}]}]);
        $('#debugLocals .expandable').first().click()""")
    assert js("$('#debugLocals .method').text()")=="fn add()"
    assert js("$('#debugLocals .editable').text()")=="extra = 8"
    js("$('#debugLocals .method').click()")
    assert js("$('#variableTip').is('[hidden]')")=="true"
    js("$('#debugLocals .editable').click()")
    assert js("$('#variableValue:visible').val()")=="8"
    js("hot(27);$('#debugLocals .expanded').first().click()")
    assert js("$('#debugLocals .zui-listitem').length")=="1"
    print("Lazy field and method expansion, editor and collapse passed")
    js("hot(82,false,true,false);hot(122,true);hot(116,true);")
    assert calls.count(b"reload")==before+2
    print("Ctrl+R in Elements and Sources, paused guard and modifier checks passed")
    assert js("pressed.join(',')")=="debugPause,debugClear,stepOut,debugStop",js("pressed.join(',')")
    assert calls[-1]==b"debug.stop"
    print("Compact gaps, Ctrl+Alt+Break, Ctrl+Shift+F9, Shift+F11 and Shift+F5 passed")
    assert z.zionjsDestroyWindow(panel)
    print("Inspector controls, hover, links, box, declared and current values, console passed")



def test_styles():
    with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
        folder=Path(tmp)
        file=folder/"window.xml"
        file.write_text('<window><style src="demo.css"/><hlayout><pushbutton id="sample">OK</pushbutton>'
                        '<pushbutton id="fixed" width="90">Other</pushbutton></hlayout></window>')
        (folder/"demo.css").write_text('#sample { color: red !important; } #unused {color:green}')
        z.zionjsEnableDevTools(1)
        win=create(file)
        z.zionjsEnableDevTools(0)
        pump()
        def js(code):
            return evaluate(win,code)
        def snapshot():
            return json.loads(js("ZionDevTools.drain()"))["selection"]
        js("ZionDevTools.inspect(4)")
        info=snapshot()
        assert info["rules"]["width"]==["fill","default"],info
        assert info["rules"]["height"]==["fill","parent"]
        assert info["values"]["width"]>90
        assert js("$('#sample').attr('width')===undefined")=="true"
        js("ZionDevTools.inspect(3)")
        assert snapshot()["rules"]["spacing"]==["0","default"]
        js("ZionDevTools.inspect(4)")
        rules=json.loads(js("ZionDevTools.styles('rules')"))["items"]
        assert any(rule["selector"]=="element.style" for rule in rules)
        assert any(rule["file"]=="demo.css" and rule["selector"]=="#sample" and
                   rule["properties"][0][2]=="important" for rule in rules),rules
        assert not any(rule["selector"]=="#unused" for rule in rules)
        assert any(rule["file"].endswith("/pushbutton.win98.css") for rule in rules)
        def change(key,value,op="preview",kind="attribute",rule="",session=1):
            request=dict(instance=info["instance"],key=key,value=value,op=op,kind=kind,rule=rule,id=session)
            return json.loads(js("ZionDevTools.edit("+json.dumps(request)+")"))["error"]
        width=js("$('#sample')[0].offsetWidth")
        initial=info["rect"]
        assert not change("y",str(initial[1]+30),"blur")
        assert snapshot()["values"]["y"]==initial[1]+30
        assert not change("x",str(initial[0]+17))
        assert snapshot()["values"]["x"]==initial[0]+17
        assert change("x","bad","blur")
        assert snapshot()["rect"][:2]==[initial[0],initial[1]+30]
        assert not change("y","","remove")
        assert snapshot()["rect"]==initial
        assert not change("width","120")
        assert js("$('#sample')[0].offsetWidth")=="120"
        assert snapshot()["edits"]["width"]=="120"
        assert change("width","2bad")
        assert not change("width","","cancel")
        assert js("$('#sample')[0].offsetWidth")==width
        assert not change("disabled","true","apply")
        assert js("$('#sample')[0].disabled")=="true"
        assert not change("disabled","","remove")
        assert js("$('#sample')[0].disabled")=="false"
        assert not change("width","136px","blur",kind="css")
        assert not change("background-color","orange",kind="css")
        assert not change("background-color","","cancel",kind="css")
        assert js("$('#sample')[0].offsetWidth")=="136"
        assert not change("width",width+"px","apply",kind="css")
        assert not change("width","136px",kind="css")
        assert js("$('#sample')[0].offsetWidth")=="136"
        assert not change("width","","cancel",kind="css")
        assert js("$('#sample')[0].offsetWidth")==width
        assert not change("background-color","#456789",kind="css")
        assert js("$('#sample').css('background-color')")=="rgb(69, 103, 137)"
        assert not change("background-color","","cancel",kind="css")
        shared=next(r for r in rules if r["file"].endswith("/pushbutton.win98.css"))
        assert not change("background-color","#123456",kind="css",rule=shared["id"])
        assert js("$('#fixed').css('background-color')")=="rgb(18, 52, 86)"
        assert not change("background-color","","cancel",kind="css")
        assert js("$('#fixed').css('background-color')")!="rgb(18, 52, 86)"
        assert not change("color","blue !important","apply","css",session=3)
        assert js("$('#sample').css('color')")=="rgb(0, 0, 255)"
        assert not change("color","","remove","css",session=4)
        js("ZionDevTools.theme('winxp')")
        rules=json.loads(js("ZionDevTools.styles('rules')"))["items"]
        assert any(rule["file"].endswith("/pushbutton.winxp.css") for rule in rules)
        assert not any(rule["file"].endswith("/pushbutton.win98.css") for rule in rules)
        computed={key:value for key,value,_ in json.loads(js("ZionDevTools.styles('computed')"))["items"]}
        assert computed["color"]=="rgb(255, 0, 0)" and "font-family" in computed,computed["color"]
        js("$('#sample').attr('intrinsic-width','130');ZUI.layout();ZionDevTools.inspect(4)")
        info=snapshot()
        assert info["rules"]["width"]==["130","intrinsic-width"] and info["values"]["width"]==130
        assert z.zionjsDestroyWindow(win)
        print("Layout defaults, runtime overrides, CSS origins, priority, theme replacement and computed values passed")


def test_tray(entry):
    table = entry.parent.parent / "lang/zh_CN.xml"
    assert z.zionjsLoadTranslateTable(str(table).encode())
    z.zionjsGetTranslateTable.restype = string
    fixture = json.loads((entry.parent / "mock.json").read_text(encoding="utf8"))
    fixture["getBootstrap"]["strings"] = json.loads(z.zionjsGetTranslateTable(b"zh_CN"))
    for name, data in fixture.items():
        replies[name.encode()] = c.create_string_buffer(json.dumps(data).encode())
    z.zionjsEnableDevTools(1)
    win = create(entry)
    z.zionjsEnableDevTools(0)
    pump()
    evaluate(win, "$('#tab-profiles')[0].click()")
    pump()
    assert evaluate(win, "$('#profile-list [invoke=edit]').length===5") == "true"
    state = evaluate(win, "ZionDevTools.tabState()")
    assert "profiles" in state, state
    ids = []
    for index in (0, 4):
        evaluate(win, "ZionDevTools.pick(true);$('#profile-list [invoke=delete]')[%d].click()" % index)
        data = json.loads(evaluate(win, "ZionDevTools.drain()"))["selection"]
        assert data["rect"][2] > 0 and data["rect"][3] > 0
        assert "pushbutton.zut" in data["template"] and 'invoke="delete"' in data["html"], data
        assert evaluate(win, "$('#overlay').is('[hidden]')") == "true"
        ids.append((data["source"], data["target"]))
    assert ids[0][0] == ids[1][0] and ids[0][1] != ids[1][1], ids
    assert b"deleteProfile" not in calls
    evaluate(win, "ZionDevTools.hover(1)")
    assert evaluate(win, "$('[data-z-overlay]:visible').length===2") == "true"
    evaluate(win, "ZionDevTools.hover(0)")
    assert evaluate(win, "$('[data-z-overlay=selected]:visible').length===1") == "true"
    assert evaluate(win, "$('[data-z-overlay=hover]:visible').length===0") == "true"
    assert json.loads(evaluate(win, """ZionDevTools.execute("$0.getAttribute('invoke')")"""))["text"] == "delete"
    assert json.loads(evaluate(win, "ZionDevTools.execute('1+2')"))["text"] == "3"
    assert json.loads(evaluate(win, "ZionDevTools.execute('throw Error(123)')"))["kind"] == "error"
    assert evaluate(win, "ZionDevTools.theme('modern')")=="modern"
    assert evaluate(win, "ZionDevTools.theme('win98')")=="win98"
    evaluate(win, "$('#profile-list [invoke=edit]')[4].click()")
    assert evaluate(win, "$('#profile-app-name').val()") == "BROWSER.EXE"
    assert z.zionjsDestroyWindow(win)
    print("ZTrayIt preview, real row binding, separate instance IDs, pick without delete passed", ids)


if __name__ == "__main__":
    assert __debug__
    test_gate()
    test_plain_template()
    test_statusbar()
    test_component_roots()
    test_inspector()
    test_styles()
    if len(sys.argv)>1:
        test_tray(Path(sys.argv[1]).resolve())
