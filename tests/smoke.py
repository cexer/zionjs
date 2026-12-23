"""Run against build.bat output or a relocated SDK. Standard library only."""
from pathlib import Path
import ctypes as c
import os
import re
import subprocess
import sys
import tempfile
import shutil

def abi(bin_dir):
    import threading
    import json
    ptr = c.c_void_p
    string = c.c_char_p
    user = c.windll.user32
    user.IsWindow.argtypes = user.IsWindowVisible.argtypes = [ptr]
    kernel = c.windll.kernel32
    kernel.GetModuleHandleW.restype = ptr
    with os.add_dll_directory(str(bin_dir)):
        z = c.CDLL(str(bin_dir / "zionjs.dll"))
    Handler = c.CFUNCTYPE(ptr,ptr,string,string,ptr)
    LogHandler = c.CFUNCTYPE(None,c.c_int,string,c.c_int,string,ptr)
    class LogOptions(c.Structure):
        _fields_ = [("level",c.c_int),("callback",LogHandler),("opaque",ptr)]
    ConsoleHandler=c.CFUNCTYPE(None,ptr,c.c_int,string,c.c_int,string,ptr)
    class Options(c.Structure):
        _fields_ = [("size",c.c_uint32),("entry",string),("onWebCall",Handler),("opaque",ptr),("onConsole",ConsoleHandler),("preview",c.c_int32)]
    for name, result, args in [
        ("zionjsGetOSLanguage",string,[]),
        ("zionjsSetLogOptions",c.c_int,[c.POINTER(LogOptions)]),
        ("zionjsLoadTranslateTable",c.c_int,[string]),("zionjsSetTranslateLanuage",c.c_int,[string]),
        ("zionjsGetTranslateTable",string,[string]),("zionjsGetTranslateString",string,[string,string,string]),
        ("zionjsAlloc",ptr,[c.c_size_t]),("zionjsFree",None,[ptr]),
        ("zionjsCreateWindow",ptr,[c.POINTER(Options)]),("zionjsGetVersion",c.c_uint32,[]),
        ("zionjsGetCacheState",string,[ptr]),("zionjsGetLastError",string,[]),
        ("zionjsGetHwnd",ptr,[ptr]),("zionjsCloseWindow",c.c_int,[ptr]),
        ("zionjsGetLuaState",ptr,[ptr]),("zionjsGetWebView",ptr,[ptr]),
        ("zionjsDestroyWindow",c.c_int,[ptr]),("zionjsRunWindow",c.c_int,[ptr]),
        ("zionjsShowWindow",c.c_int,[ptr]),("zionjsRunLoop",c.c_int,[]),("zionjsQuitLoop",c.c_int,[]),
        ("zionjsParseTemplate",string,[string]),("zionjsParseTemplateFile",string,[string]),
        ("zionjsPostToWeb",c.c_int,[ptr,string,string])]:
        fn=getattr(z,name)
        fn.restype,fn.argtypes=result,args
    assert z.zionjsGetVersion()==0x00010000  # ABI 1.0 until first release
    locale=c.create_unicode_buffer(85)
    assert kernel.LCIDToLocaleName(kernel.GetUserDefaultUILanguage(),locale,len(locale),0)
    assert z.zionjsGetOSLanguage()==locale.value.replace("-","_").encode()
    print("OS language", z.zionjsGetOSLanguage(),flush=True)
    logs=[]
    marker=c.c_int(17)
    @LogHandler
    def on_log(level,source,line,message,opaque):
        logs.append((level,source,line,message,opaque))
    def log_level(level):
        opts=LogOptions(level,on_log,c.addressof(marker))
        assert z.zionjsSetLogOptions(c.byref(opts))
        opts.level=3
        opts.opaque=None  # caller storage must not be retained
    @LogHandler
    def reconfigure(level,source,line,message,opaque):
        logs.append((level,source,line,message,opaque))
        z.zionjsAlloc(0)  # nested failures must not recursively log
        z.zionjsSetLogOptions(None)
    assert z.zionjsSetLogOptions(c.byref(LogOptions(0,reconfigure,None)))
    assert not z.zionjsParseTemplate(b"<invalid")
    assert not z.zionjsAlloc(0) and len(logs)==1
    assert z.zionjsSetLogOptions(c.byref(LogOptions(0,LogHandler(),None)))
    assert not z.zionjsAlloc(0) and len(logs)==1
    logs.clear()
    log_level(0)
    z.zionjsFree(None)
    assert not z.zionjsAlloc(0) and z.zionjsGetLastError()
    assert not z.zionjsAlloc(c.c_size_t(-1).value) and z.zionjsGetLastError()
    for n in (1, 17, 4096, 1024*1024):
        buf=z.zionjsAlloc(n)
        assert buf and buf%16==0
        c.memset(buf,0xA5,n)
        assert c.string_at(buf+n-1,1)==b"\xa5"
        z.zionjsFree(buf)
    data=b"<static>cross-thread</static>\0"
    buf=z.zionjsAlloc(len(data))
    assert buf
    c.memmove(buf,data,len(data))
    assert b"cross-thread" in z.zionjsParseTemplate(c.cast(buf,string))
    free_thread=threading.Thread(target=z.zionjsFree,args=(buf,))
    free_thread.start()
    free_thread.join()
    print("Shared buffer, alignment, zero/oversize and cross-thread free passed",flush=True)
    assert not z.zionjsCreateWindow(None) and z.zionjsGetLastError()
    assert not z.zionjsParseTemplate(b"<bad") and z.zionjsGetLastError()
    assert logs[-1][0:2]==(3,b"template.cpp") and logs[-1][3]==z.zionjsGetLastError(),logs[-1]
    assert not z.zionjsParseTemplateFile(b"../bad.xml")
    assert b"A &amp; B" in z.zionjsParseTemplate(b"<static>A &amp; B</static>")
    assert b"themes/ink.css" in z.zionjsParseTemplateFile(b"app/standalone.xml")
    assert not (bin_dir/"app/standalone.html").exists()
    mixed=z.zionjsParseTemplate(b'<window><style src="a.css"/><style>.x{color:red}</style><script src="a.js"/><script><![CDATA[if(a<b) ok()]]></script></window>')
    assert mixed.index(b'a.css') < mixed.index(b'</head>') < mixed.index(b'.x{color:red}')
    assert mixed.index(b'if(a<b) ok()') < mixed.index(b'layout.js') < mixed.index(b'a.js')
    for child in [b'<script src="../file.js"/>',b'<style src="x.js"/>',b'<script src="a.js">bad</script>']:
        assert not z.zionjsParseTemplate(b'<window>'+child+b'</window>')
    default=z.zionjsParseTemplate(b"<window/>")
    assert default and b"zionjs/themes/win98.css" in default
    assert default==z.zionjsParseTemplate(b'<window theme="win98"/>')
    assert b'id="titlebar"' not in default and b'zui-dragstrip' in default
    for mask in range(8):
        names=[name for i,name in enumerate(["min","max","close"]) if mask & (1<<i)]
        html=z.zionjsParseTemplate(('<window buttons="'+'|'.join(names)+'" draggable="false"/>').encode())
        assert html and (b'id="titlebar"' in html)==bool(mask) and b'zui-dragstrip' not in html
        for short,full in [("min","minimize"),("max","maximize"),("close","close")]:
            assert (('id="'+full+'"').encode() in html)==(short in names)
    for attr in ['buttons="min|max|min"','buttons="zoom"','buttons="min|"','resizable="x"','draggable="maybe"','size="0x400"','size="400x"','size="500x300x200"','max="600x500" min="610x310"',
                 'size="820x510" max="800x600"','min="400x-1"','width="300"','size="9999999999999x500"']:
        assert not z.zionjsParseTemplate(("<window "+attr+"/>").encode()),attr
    import zut_syntax
    zut_syntax.verify(z,bin_dir)
    assert not kernel.GetModuleHandleW("wke.dll")
    print("parse only: WKE not loaded",flush=True)
    # The catalogue must outlive the source files. Test only our temporary copy.
    load,select=z.zionjsLoadTranslateTable,z.zionjsSetTranslateLanuage
    table,text=z.zionjsGetTranslateTable,z.zionjsGetTranslateString
    zh,en=bin_dir/"app/zh_CN.xml",bin_dir/"app/en_US.xml"
    zh.write_text('<Lang name="zh-CN"><Strings><S key="greet">你好</S><S key="blank"/><S key="literal">A &amp; &quot;B&quot;&#10;C</S></Strings></Lang>',encoding="utf8")
    en.write_text('<Lang><Strings><S key="greet">Hello</S><S key="blank"/></Strings></Lang>',encoding="utf8")
    for level in range(4):
        logs.clear()
        log_level(level)
        assert z.zionjsParseTemplate(b"<static>private-content</static>")
        assert load(b"app/zh_CN.xml")
        assert not select(b"unavailable")
        assert not z.zionjsSetLogOptions(c.byref(LogOptions(4,on_log,None)))
        assert not z.zionjsSetLogOptions(c.byref(LogOptions(-1,on_log,None)))
        assert not z.zionjsAlloc(0)
        assert {row[0] for row in logs}==({0,1,3} & set(range(level,4))),logs
        assert all(src.endswith(b".cpp") and line>0 and msg and arg==c.addressof(marker)
                   for _,src,line,msg,arg in logs)
        assert all(b"private-content" not in row[3] for row in logs)
    log_level(0)
    long_id=b"absent"+b"x"*1024
    assert not select(long_id) and logs[-1][3].endswith(long_id)
    assert load(b"app/zh_CN.xml") and load(str(en).encode())
    assert select(b"zh_CN")
    assert table(b"fr_FR")==table(b"en_US")
    assert text(b"greet",b"default",b"fr_FR")==b"Hello"
    assert text(b"greet",None,None)=="你好".encode()
    assert select(b"absent") and table(None)==table(b"en_US")
    assert select(b"zh_CN")
    assert not select(long_id+b"/") and table(None)==table(b"zh_CN")
    assert json.loads(table(None))=={"greet":"你好","blank":"","literal":'A & "B"\nC'}
    assert json.loads(table(b"en-US"))=={"greet":"Hello","blank":""}
    assert text(b"greet",None,b"en_US")==b"Hello" and text(b"greet",None,None)=="你好".encode()
    assert text(b"missing",b"fallback",None)==b"fallback" and text(b"missing",None,b"")==b"missing"
    assert text(b"blank",b"x",None)==b"" and table(b"absent")==table(b"en_US")
    zh.write_text('<Lang><Strings><S key="greet">1</S><S key="greet">2</S></Strings></Lang>')
    assert not load(str(zh).encode())
    assert logs[-1][0:2]==(3,b"lang_service.cpp"), logs[-1]
    zh.rename(zh.with_suffix(".unused"))
    en.rename(en.with_suffix(".unused"))
    assert text(b"greet",None,None)=="你好".encode()
    records=[]
    languages=[]
    methods=[]
    reply=c.create_string_buffer(b'{"ok":true}')
    @Handler
    def callback(window,method,args,opaque):
        methods.append(method)
        if method == b"ping":
            records.append((window,opaque,json.loads(args)))
            if len(records) in (2,3): z.zionjsQuitLoop()
        if method==b"switch":
            return c.addressof(reply) if select(b"en_US") else None
        if method==b"language":
            languages.append((opaque,json.loads(args)))
            if len(languages)==3: z.zionjsQuitLoop()
        if method == b"destroy":
            z.zionjsDestroyWindow(window)
        return c.addressof(reply)
    console_records=[]
    @ConsoleHandler
    def console(window,level,source,line,message,opaque):
        console_records.append((window,opaque,level,source,line,message.decode("utf8")))
    def create(name,ctx):
        options=Options(c.sizeof(Options),name,callback,ctx,console)
        return z.zionjsCreateWindow(c.byref(options))
    assert not create(b"../outside.xml",1)
    assert not create(b"app/badsize.xml",1)
    contexts=(c.c_uint64*2)(101,202)
    pa,pb=c.addressof(contexts),c.addressof(contexts)+c.sizeof(c.c_uint64)
    cache=bin_dir/"app/standalone.html"
    cache.write_bytes(b"invalid cache")
    log_level(2)
    logs.clear()
    a=create(b"app/standalone.xml",pa)
    assert len(logs)==1 and logs[0][0]==2 and b"cache" in logs[0][3],logs
    log_level(0)
    assert a,z.zionjsGetLastError()
    b=create(b"app/standalone.xml",pb)
    assert b and b!=a,z.zionjsGetLastError()
    assert z.zionjsGetCacheState(a)==b"written" and z.zionjsGetCacheState(b)==b"hit"
    ha,hb=map(z.zionjsGetHwnd,(a,b))
    assert ha and hb and ha!=hb
    from ctypes.wintypes import RECT
    rect=RECT()
    assert user.GetClientRect(ptr(ha),c.byref(rect))
    dpi=user.GetDpiForWindow(ptr(ha))
    assert abs(rect.right-632*dpi/96)<1 and abs(rect.bottom-414*dpi/96)<1,(rect.right,rect.bottom,dpi)
    assert not user.IsWindowVisible(ha) and not user.IsWindowVisible(hb)
    lua=c.CDLL(str(bin_dir/"lua51.dll"))
    lua.lua_gettop.argtypes=[ptr]
    lua.lua_pushnumber.argtypes=[ptr,c.c_double]
    la,lb=map(z.zionjsGetLuaState,(a,b))
    assert la and lb and la!=lb
    assert lua.lua_gettop(la)==lua.lua_gettop(lb)==0
    lua.lua_pushnumber(la,10)
    assert lua.lua_gettop(la)==1 and lua.lua_gettop(lb)==0
    wke=c.CDLL(str(bin_dir/"wke.dll"))
    wke.wkeGetWidth.argtypes=[ptr]
    wke.wkeIsLoading.argtypes=[ptr]
    wke.wkeIsLoading.restype=c.c_bool
    wke.wkeGetVersionString.restype=string
    assert b"webkit build 98096" in wke.wkeGetVersionString()
    wa,wb=map(z.zionjsGetWebView,(a,b))
    assert wa and wb and wa!=wb
    assert wke.wkeGetWidth(wa)>0 and wke.wkeGetWidth(wb)>0
    print("two HWNDs, two WKE views and two live Lua states",flush=True)
    # Use a third view so the ZionJS windows keep their installed callbacks.
    wke.wkeCreateWebView.restype=ptr
    raw=wke.wkeCreateWebView()
    assert raw
    Request=c.CFUNCTYPE(None,ptr,ptr)
    Painted=c.CFUNCTYPE(None,ptr,ptr,ptr,c.c_int,c.c_int,c.c_int,c.c_int)
    for method,params,ret in [
        ("wkeResize",[ptr,c.c_int,c.c_int],None),("wkeSetDirty",[ptr,c.c_bool],None),
        ("wkeAddDirtyArea",[ptr,c.c_int,c.c_int,c.c_int,c.c_int],None),
        ("wkeOnRepaintRequested",[ptr,Request,ptr],None),("wkeOnPaintUpdated",[ptr,Painted,ptr],None),
        ("wkeDestroyWebView",[ptr],None),("wkeRepaintIfNeeded",[ptr],c.c_bool)]:
        fn=getattr(wke,method)
        fn.argtypes=params
        fn.restype=ret
    edges,painted=[],[]
    @Request
    def requested(v,ctx):
        edges.append((v,ctx))
    @Painted
    def after(v,ctx,dc,x,y,w,h):
        painted.append((x,y,w,h))
        if len(painted)==1:
            wke.wkeAddDirtyArea(v,4,5,8,9)
    try:
        wke.wkeResize(raw,180,100)
        wke.wkeOnRepaintRequested(raw,requested,43)
        wke.wkeOnPaintUpdated(raw,after,None)
        wke.wkeAddDirtyArea(raw,1,1,5,6)
        assert edges==[(raw,43)]
        assert wke.wkeRepaintIfNeeded(raw)
        assert len(edges)==2 and wke.wkeRepaintIfNeeded(raw)
        assert painted[-1]==(4,5,8,9) and not wke.wkeRepaintIfNeeded(raw),painted
        print("Dirty edge coalescing and invalidation during paint passed")
    finally:
        wke.wkeDestroyWebView(raw)
    # A one-way event changes JS state only. Mutate both inputs before pumping.
    event=c.create_string_buffer(b"store")
    body=c.create_string_buffer(b'{"value":17}')
    for win in (a,b):
        assert z.zionjsPostToWeb(win,event,body)
    event.value=b"other"
    body.value=b'{"value":99}'
    assert z.zionjsPostToWeb(a,b"no-listener",b"{}")
    assert not methods
    payload=z.zionjsAlloc(2)
    assert payload
    try:
        for win,value in ((a,b"1"),(b,b"2")):
            c.memmove(payload,value+b"\0",2)
            assert z.zionjsPostToWeb(win,b"probe",c.cast(payload,string))
    finally:
        z.zionjsFree(payload)  # Both posts copy their input before returning.
    assert z.zionjsRunLoop()==0,z.zionjsGetLastError()
    assert not user.IsWindowVisible(ha) and not user.IsWindowVisible(hb)
    assert not wke.wkeIsLoading(wa) and not wke.wkeIsLoading(wb)
    assert methods==[b"ping",b"ping"],methods
    for win,context in [(a,pa),(b,pb)]:
        actual=[r[2:] for r in console_records if r[:2]==(win,context)]
        assert actual==[(0,b"console.debug",0,"debug"),(1,b"console.log",0,'中文 {"a":1}'),
                        (1,b"console.info",0,"info"),(2,b"console.warn",0,"warning"),
                        (3,b"console.error",0,"error"),(3,b"console.assert",0,"failed")],actual
    assert not any(b"console." in src for _,src,_,_,_ in logs)
    print("per-window console levels, UTF-8 and delivery without duplicates passed",flush=True)
    web=[(level,line,text.decode("utf8")) for level,src,line,text,_ in logs if src==b"check.js"]
    assert web==[(0,12,"progress 100% %s"),(1,13,"中文"),(2,14,"notice"),(3,15,"test error")]*2,web
    assert sum(src==b"web" and level==1 and text==b"short" for level,src,_,text,_ in logs)==2
    print("ZionJS.log levels, source, line, UTF-8 and one-way delivery passed",flush=True)
    print("Event name and JSON copied; only explicit JS calls reached onWebCall",flush=True)
    assert sorted(records,key=lambda row:row[1])==[(a,pa,[1,17,"rgb(11, 22, 33)"]),(b,pb,[2,17,"rgb(11, 22, 33)"])],records
    assert z.zionjsPostToWeb(a,b"switch",b"{}")
    assert z.zionjsRunLoop()==0,z.zionjsGetLastError()
    assert (pa,["before","Hello","你好","Hello","fallback","","你好"]) in languages,languages
    for ctx in (pa,pb):
        assert (ctx,["en_US","Hello","Hello","Hello","Hello","draft"]) in languages,languages
    assert len(languages)==3 and text(b"greet",None,None)==b"Hello"
    print("resident tables, live native lookup, JS cache and both translated windows passed",flush=True)
    assert z.zionjsShowWindow(a) and z.zionjsShowWindow(b)
    assert user.IsWindowVisible(ha) and user.IsWindowVisible(hb)
    # Evaluate through the real WKE world, then check the HWND after queued operations.
    from ctypes.wintypes import MSG
    wke.wkeRunJS.argtypes=[ptr,string]
    wke.wkeRunJS.restype=c.c_longlong
    wke.wkeGlobalExec.argtypes=[ptr]
    wke.wkeGlobalExec.restype=ptr
    wke.wkeJSIsTrue.argtypes=[ptr,c.c_longlong]
    wke.wkeJSIsTrue.restype=c.c_bool
    def verify(script):
        value=wke.wkeRunJS(wa,script.encode())
        assert wke.wkeJSIsTrue(wke.wkeGlobalExec(wa),value),script
        msg=MSG()
        while user.PeekMessageW(c.byref(msg),ptr(ha),0,0,1):
            user.TranslateMessage(c.byref(msg))
            user.DispatchMessageW(c.byref(msg))
    verify("ZionJS.ui===ZUI && ZionJS.i18n===ZI18N && ZT===ZI18N.text && !ZionJS.bridge && !window.T && !window.ZionJSTemplate")
    # Send pointer events to this WKE view, without moving the desktop cursor.
    wke.wkeFireMouseEvent.argtypes=[ptr,c.c_uint,c.c_int,c.c_int,c.c_uint]
    wke.wkeFireMouseEvent.restype=c.c_bool
    wke.wkeJSToTempString.argtypes=[ptr,c.c_longlong]
    wke.wkeJSToTempString.restype=string
    def drag(selector, dx, dy, edge=False, before_up=None):
        x0='r.right-2' if edge else 'r.left+r.width/2'
        script='JSON.stringify((function(r){return ['+x0+',r.top+r.height/2];})(document.querySelector("'+selector+'").getBoundingClientRect()))'
        value=wke.wkeRunJS(wa,script.encode())
        x,y=json.loads(wke.wkeJSToTempString(wke.wkeGlobalExec(wa),value))
        for msg,a1,a2,flags in [(0x200,0,0,0),(0x201,0,0,1),(0x200,dx,dy,1),(0x202,dx,dy,0)]:
            if msg == 0x202 and before_up:
                before_up()
            wke.wkeFireMouseEvent(wa,msg,round((x+a1)*dpi/96),round((y+a2)*dpi/96),flags)
    verify("""Object.getOwnPropertyNames(ZUI).filter(function(k){return typeof ZUI[k]==="function";})
        .sort().join(",")==="clone,component,emit,install,layout,mount,notify,on,pixels,resolve,templates,theme,tie,translate,unmount,update"
        && !("state" in ZUI) && !("provider" in ZUI) && !("requires" in ZUI)""")
    verify("""(function(){
        var errors=0, source={}, seen, hooks=[], detail, target=$("<button>");
        ZUI.install(function(ui){ seen=ui; });
        ZUI.on("example",function(a,b){ hooks.push(a,b); });
        ZUI.emit("example",1,2);
        try { ZUI.component("layout",{mount:function(){}}); } catch(e) { errors++; }
        target.on("example",function(e){ detail=e.originalEvent.detail; });
        ZUI.notify(target,"example",source);
        return seen===ZUI && errors===1 && !("$layout" in window) &&
            hooks.join(",")==="1,2" && detail===source &&
            ZUI.templates("#zui-okcancelbox").length===1;
    })()""")
    verify("""(function(){
        var box=$('<div id="test-owner"><span fragment="badge"><b>A</b></span></div>');
        ZUI.mount(box);
        var first=ZUI.clone(box,"badge"), second=ZUI.clone(box[0],"badge");
        $(first).find("b").text("B");
        if (first===second || second.parentNode || $(second).text()!=="A" ||
            $(ZUI.clone(box,"badge")).text()!=="A" || $(first).text()!=="B") return false;
        var failures=0;
        try { ZUI.clone(box); } catch(e) { if (/Expected a fragment name/.test(e.message)) failures++; }
        try { ZUI.clone(box,"  "); } catch(e) { if (/Expected a fragment name/.test(e.message)) failures++; }
        try { ZUI.clone(box,"unknown"); } catch(e) { if (/Missing fragment unknown/.test(e.message)) failures++; }
        try { ZUI.clone(box,"constructor"); } catch(e) { if (/Missing fragment constructor/.test(e.message)) failures++; }
        return failures===4 && !("part" in ZUI);
    })()""")
    print("WKE clone: independent deep copies, DOM and jQuery, required and missing fragment checks passed",flush=True)
    verify("""window.savedSizes=[];
        window.releaseH=$hsplitter("#horizontal").bind($("#left"),120,function(w){savedSizes.push(w);});
        window.releaseV=$("#vertical").vsplitter.bind($("#upper"),999,function(h){savedSizes.push(h);});
        $("#left").width()===120 && $("#upper").height()===80 &&
        $("#horizontal").css("cursor")==="col-resize" && $("#vertical").css("cursor")==="row-resize" """)
    drag("#horizontal",35,5)
    drag("#vertical",15,20)
    verify('$("#left").width()===155 && $("#upper").height()===100 && savedSizes.join(",")==="155,100"')
    drag("#vertical",0,40)
    drag("#vertical",0,-90)
    drag("#vertical",20,0)
    verify('$("#upper").height()===40 && savedSizes.join(",")==="155,100,110,40"')
    verify('releaseV(); releaseH(); true')
    drag("#vertical",0,20)
    verify('$("#upper").height()===40 && savedSizes.length===4')
    print("WKE H/V splitter drags, clamping, one commit, cross-axis and disposal passed",flush=True)
    verify("""(function(){
        var fields=$('<input><input>'), last='';
        if (fields.tie('start',function(v){last=v;})!==fields || fields.eq(1).val()!=='start') return false;
        fields.eq(0).val('next').trigger('input');
        if (last!=='next') return false;
        ZUI.tie(fields.eq(1),'test',function(v){last=v;});
        fields.eq(1).val('ok').trigger('change');
        return last==='ok' && fields.translate()===fields && $.fn.bind!==$.fn.tie && ZUI.pixels('32%',500)===160;
    })()""")
    verify("""(function(){
        window.scopeRuns=0;
        window.globalCalls=0;
        window.fail=window.canOpen=function(){window.globalCalls++;return true;};
        window.globalCheck=function(dom,data){return data.done && dom.getAttribute("invoke")==="always";};
        var root=$("#pin").parent(), rows=[{name:"A",hasProfile:true,count:2,done:true,locked:true},
                                            {name:"B",hasProfile:false,count:1,done:false,locked:false}];
        if ($("#pin")[0].disabled || $("#pin").attr("disabled-if") ||
            ZUI.resolve(root,"disabled",rows[0])!==true || ZUI.resolve(root,"visible")!==null) return false;
        if (ZUI.resolve(root,"unknown",undefined,42)!==42) return false;
        var draft=$("#draft");
        if (ZUI.resolve(draft,"raw")!=="hello" || ZUI.resolve(draft,"live")!=="draft") return false;
        if (ZUI.resolve(draft,"missing")!==true) return false;
        $("#records").listbox.rows(rows,{choose:function(){throw Error("disabled button clicked");}});
        function open(index) {
            var trigger=$("#records .zui-listitem")[index];
            trigger.oncontextmenu({preventDefault:function(){},clientX:15,clientY:15});
            var buttons=$("#menu button");
            var result=buttons.map(function(){
                return this.getAttribute("invoke")+":"+this.disabled+":"+!this.lastElementChild.hasAttribute("hidden");
            }).get().join(",");
            $menubox('#menu').close();
            return result;
        }
        if (open(0)!=="edit:true:true,always:false:true,static:true:true") return false;
        if (open(1)!=="create:false:false,always:false:false,static:true:true") return false;
        rows[0].locked=false;
        rows[0].done=false;
        return open(0)==="edit:false:false,always:false:false,static:true:true" &&
            window.scopeRuns===1 && window.globalCalls===0;
    })()""")
    assert any(b"local failure" in row[3] for row in logs)
    assert any(b"noSuchFunction" in row[3] for row in logs)
    print("Bindings: root, eval, attr, local/global dispatch, scope reuse, menu errors and row switching passed",flush=True)
    verify("""(function(){
        var log=[], answer=function(cmd){log.push(cmd);};
        var box=$messagebox(), custom=$("#ask").messagebox;
        if (box!==$messagebox() || custom!==$("#ask").messagebox ||
            $(".zui-messagebox:not([hidden])").length) return false;
        if ($messagebox().show("<b>plain</b>",answer)!==box) return false;
        var host=$(".zui-messagebox:not([hidden])");
        if (host.find('[invoke="accept"]').text()!=="OK" || host.find('[invoke="cancel"]').text()!=="Cancel") return false;
        if (host.length!==1 || host.attr("id")!=="zui-okcancelbox" || host.find(".zui-messagebox-text").text()!=="<b>plain</b>" ||
            host.find("b").length || document.activeElement.getAttribute("invoke")!=="cancel") return false;
        host.find('[invoke="cancel"]').click().click();
        box.show("step 1",function(cmd){
            answer(cmd);
            if (cmd==="accept") box.show("step 2",answer);
        });
        host.find('[invoke="accept"]').click();
        if (host.find(".zui-messagebox-text").text()!=="step 2") return false;
        box.dismiss(); box.dismiss();
        if ($("#ask").messagebox.show({text:"Try?",callback:answer})!==custom) return false;
        if ($("#ask label").text()!=="Keep" || $("#ask .zui-messagebox-text").text()!=="Try?") return false;
        $("#ask [invoke=retry]").click();
        custom.show("cancel",answer);
        $("#ask [invoke=cancel]").click();
        $messagebox().show({text:"replace",callback:answer});
        $("#ask").messagebox.show("ESC",answer);
        box.dismiss();
        var esc=document.createEvent("Events");
        esc.initEvent("keydown",true,true);
        esc.keyCode=27;
        document.dispatchEvent(esc);
        return log.join(",")==="cancel,accept,dismiss,retry,cancel,dismiss,cancel" &&
            !$(".zui-messagebox:not([hidden])").length;
    })()""")
    print("Message boxes: direct and controller, commands, ESC, repeat, replacement and chaining passed",flush=True)
    verify("window.move(50,60) && window.resize(555,360)")
    assert user.GetWindowRect(ptr(ha),c.byref(rect)) and (rect.left,rect.top)==(50,60)
    assert abs(rect.right-rect.left-555*dpi/96)<1 and abs(rect.bottom-rect.top-360*dpi/96)<1
    verify("window.ontop(true)")
    assert user.GetWindowLongW(ptr(ha),-20)&8
    verify("window.ontop(false)")
    assert not user.GetWindowLongW(ptr(ha),-20)&8
    verify("!window.resize(-1,0) && !window.show('unknown') && !window.ontop('true') && !window.icon('invalid')")
    verify("window.icon('data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=') && !!$('#brand').attr('src')")
    verify("""(function(){
        var icon=$("#brand")[0], title=$("#caption")[0];
        var gap=title.getBoundingClientRect().left-icon.getBoundingClientRect().right;
        return gap===parseInt($(icon).css("margin-right"),10);
    })()""")
    assert user.SendMessageW(ptr(ha),0x7f,0,0) and user.SendMessageW(ptr(ha),0x7f,1,0)
    verify("window.hide()")
    assert not user.IsWindowVisible(ha) and user.IsWindowVisible(hb)
    verify("window.show('minimize')")
    assert user.IsIconic(ptr(ha))
    verify("window.show('maximize') && window.show('maximize')")
    assert user.IsZoomed(ptr(ha))
    verify("window.sync(); document.documentElement.hasAttribute('maximized')")
    verify("window.show()")
    assert user.IsWindowVisible(ha) and not user.IsZoomed(ptr(ha)) and not user.IsIconic(ptr(ha))
    print("JS namespaces, jQuery chain and seven window methods passed",flush=True)
    assert user.SetWindowPos(ptr(ha),None,0,0,20,20,0x16)
    assert user.GetClientRect(ptr(ha),c.byref(rect))
    assert abs(rect.right-400*dpi/96)<1 and abs(rect.bottom-300*dpi/96)<1
    assert user.SetWindowPos(ptr(ha),None,0,0,4000,3000,0x16)
    assert user.GetClientRect(ptr(ha),c.byref(rect))
    assert abs(rect.right-750*dpi/96)<1 and abs(rect.bottom-480*dpi/96)<1,(rect.right,rect.bottom)
    user.ShowWindow(ptr(ha),3)
    assert user.GetClientRect(ptr(ha),c.byref(rect)) and user.IsZoomed(ptr(ha))
    assert rect.right<=750*dpi/96+1 and rect.bottom<=480*dpi/96+1,(rect.right,rect.bottom)
    user.ShowWindow(ptr(ha),9)
    print("size/min/max and Win98 default passed",flush=True)
    assert z.zionjsPostToWeb(a,b"end",b"{}")
    assert z.zionjsRunWindow(a)==0,z.zionjsGetLastError()
    assert not user.IsWindow(ha) and user.IsWindow(hb)
    assert not z.zionjsGetLuaState(a) and not z.zionjsDestroyWindow(a)
    assert z.zionjsPostToWeb(b,b"probe",b"3")
    assert z.zionjsRunLoop()==0 and records[-1][0:2]==(b,pb)
    assert z.zionjsGetWebView(b)==wb and lua.lua_gettop(lb)==0
    assert z.zionjsDestroyWindow(b) and not user.IsWindow(hb)
    # No application scripts. Observe built-in behavior without wiring controllers.
    auto=create(b"app/automatic.xml",pa)
    assert auto,z.zionjsGetLastError()
    ha,wa=z.zionjsGetHwnd(auto),z.zionjsGetWebView(auto)
    dpi=user.GetDpiForWindow(ptr(ha))
    thread=threading.Timer(.35,z.zionjsQuitLoop)
    thread.start()
    assert z.zionjsRunLoop()==0,z.zionjsGetLastError()
    thread.join()
    verify("""(function(){
        var shell=$(".zui-window"), tracks=shell.children(".zui-vlayout");
        var title=tracks.children("#titlebar"), content=tracks.children(".zui-panel.zui-window-content");
        return shell.length===1 && !shell.is("[axis]") && tracks.length===1 && tracks.is('[axis="vertical"]') &&
            title.length===1 && content.length===1 && !content.is(".zui-frame,[axis]") &&
            content.children(".zui-vlayout").length===1 &&
            title[0].getBoundingClientRect().bottom===content[0].getBoundingClientRect().top &&
            content[0].getBoundingClientRect().bottom===shell[0].getBoundingClientRect().bottom;
    })()""")
    verify("""$("#widgets").is(":visible") && $("#second").is("[hidden]") &&
        $("#format").val()==="jpg" && $("#reading").text()==="50" &&
        $("#files")[0].offsetWidth===160 && $("#top")[0].offsetHeight===70 &&
        $("#settings .zui-checkbox").length===1 && $(".zui-statusbar").text()==="Ready" &&
        $("#left-vfl")[0].offsetWidth===$("#right-vfl")[0].offsetWidth""")
    verify("""(function(){
        var a=$gridbox("#table"), b=$("#table").gridbox;
        if (a!==b || a!==$gridbox($("#table")[0]) || typeof window.$window!=="undefined") return false;
        if (a.dom[0]!==$("#table")[0] || a.dom.gridbox!==a || a.dom.width()!==$("#table").width()) return false;
        a.dom.addClass("jq-roundtrip").attr("title","Round trip");
        if (!$("#table").hasClass("jq-roundtrip") || b.dom.attr("title")!=="Round trip") return false;
        b.dom.removeClass("jq-roundtrip").removeAttr("title");
        if (Object.getOwnPropertyDescriptor(a,"dom").writable || $listbox("#files").dom.listbox.dom[0]!==$("#files")[0]) return false;
        a.fit();
        if (a.widths()[0]!==$("#table th")[0].offsetWidth || $listbox("#files")!==$("#files").listbox) return false;
        var failures=0;
        try { $gridbox("#files"); } catch(e) { ++failures; }
        try { $("#missing").gridbox; } catch(e) { ++failures; }
        try { $("#table,#files").gridbox; } catch(e) { ++failures; }
        if(failures!==3) return false;
        try { ZUI.component("width",{mount:function(){}}); } catch(e) { ++failures; }
        window.$taken=42;
        try { ZUI.component("taken",{mount:function(){}}); } catch(e) { ++failures; }
        if (failures!==5 || window.$taken!==42 || "taken" in $.fn) return false;
        delete window.$taken;
        var count=0, disposed=0;
        ZUI.component("sample",{mount:function(dom) {
            this.id=++count;
            var ctx=this;
            return {width:function(){return ctx.id;}};
        },update:function(dom,n){this.id=n;},unmount:function(){++disposed;}});
        var group=ZUI.sample;
        if (!group || group===ZUI.gridbox || ZUI.gridbox===ZUI.listbox) return false;
        group.marker=7;
        group.read=function () { return this.marker; };
        if (ZUI.gridbox.marker!==undefined || ZUI.marker!==undefined) return false;
        var pair=$('<div zui-init="sample"></div><div zui-init="sample"></div>').appendTo(document.body);
        ZUI.mount(document);
        var first=pair.eq(0), second=pair.eq(1);
        ZUI.update(first,5);
        var ok=first.sample.dom.width()===first.width() && first.sample.width()===5 && $sample(second).width()===2 && typeof first.width==="function";
        ZUI.unmount(first); ZUI.unmount(second); pair.remove();
        return ok && ZUI.sample.read()===7 && disposed===2 && a===$("#table").gridbox && $slider("#volume")===$("#volume").slider;
    })()""")
    print("WKE dual component access, jQuery dom roundtrip, identity, isolation, lifecycle, wrong targets passed",flush=True)
    drag("#bar-x",36,0)
    drag("#bar-y",0,20)
    verify('$("#files")[0].offsetWidth===196 && $("#top")[0].offsetHeight===90')
    drag("#volume",55,0)
    verify('$("#volume").val()!=="50" && $("#reading").text()===$("#volume").val()')
    verify('window.beforeWidth=$("#table th")[0].offsetWidth; beforeWidth>0')
    def cancel_columns():
        verify('ZUI.gridbox.dragOwner===$("#table")[0] && $("#table").gridbox.widths()[0]===beforeWidth+18')
        verify('ZUI.gridbox.cancelDrag(); ZUI.gridbox.dragOwner===null && $gridbox("#table").widths()[0]===beforeWidth')
    verify('window.changes=0; $("#table").on("columnresize",function(){changes++;}); ZUI.gridbox.dragOwner===null')
    drag("#table th",18,0,True,cancel_columns)
    verify('changes===0 && ZUI.gridbox.dragOwner===null && $("#table").gridbox.widths()[0]===beforeWidth')
    drag("#table th",18,0,True)
    verify('changes===1 && ZUI.gridbox.dragOwner===null')
    print("Shared grid drag owner, cancel, width restoration and normal commit passed",flush=True)
    verify('$("#table th")[0].offsetWidth===beforeWidth+18')
    drag("#table td",0,0)
    drag("#files .zui-listitem",0,0)
    verify('$("#table tr.selected").length===1 && $("#files .selected").length===1')
    verify("""$("#files .selected").trigger("contextmenu");
        $("#menu button").length===2 && $("#menu hr").length===1 &&
        !$("#menu i").last().is("[hidden]")""")
    verify('$("#menu button").first().click(); $("#menu").is("[hidden]")')
    drag("#enabled",0,0)
    verify('$("#enabled").prop("checked")')
    drag("#tab-second",0,0)
    verify('$("#other").is(":visible") && $("#image")[0].complete && $("#widgets").is("[hidden]")')
    drag("#tab-widgets",0,0)
    verify('$("#enabled").prop("checked") && $("#top")[0].offsetHeight===90')
    assert z.zionjsDestroyWindow(auto)
    print("XML-only controls, slider output, splitters, grid resize, selection, menu and retained tabs passed",flush=True)
    from component_styles import verify_styles
    verify_styles(z,bin_dir,create,pa,wke)
    assert list(contexts)==[101,202]
    print("opaque pointers preserved for both windows",flush=True)
    assert not z.zionjsQuitLoop()
    for size in (Options.onConsole.offset, Options.preview.offset, c.sizeof(Options)+8):
        invalid=Options(size,b"app/standalone.xml",callback,3)
        assert not z.zionjsCreateWindow(c.byref(invalid))
    again=create(b"app/standalone.xml",3)
    assert again,z.zionjsGetLastError()
    assert z.zionjsCloseWindow(again)
    assert z.zionjsRunWindow(again)==0
    assert not z.zionjsGetHwnd(again)
    print("Recreated and destroyed after final window",flush=True)
    thread=threading.Timer(.08,z.zionjsQuitLoop)
    thread.start()
    assert z.zionjsRunLoop()==0
    thread.join()
    print("multi-window, custom theme, close and cross-thread quit passed",flush=True)
    assert z.zionjsSetLogOptions(None)
    output=b"\n".join(r[3] for r in logs)
    for token in (b"Window created",b"cache hit",b"WKE document ready",b"Web call",b"Queued web event",
                  b"Dispatch event",b"Language selected",b"Message loop ended",b"WKE shutdown"):
        assert token in output,token
    assert b"draft" not in output
    print("logging: filtering, source, line, opaque, recursion, unregister and lifecycle passed",flush=True)

def run(root):
    with tempfile.TemporaryDirectory(prefix="ZionJS 移动测试 ") as directory:
        test = Path(directory)
        home = test / "bin"
        shutil.copytree(root / "bin",home,ignore=shutil.ignore_patterns("log","zdevtools.ini","*.html","*.pdb","*-d.*"))
        assert all(f.suffix.lower()==".dll" or f.name in ("zionjs","tests","tests.exe","zdevtools.exe") for f in home.iterdir())
        ui=home/"tests"
        def demo(name,extra=(),ok=True):
            from datetime import date
            def daily():
                return home / "log" / ("tests-"+date.today().isoformat()+".log")
            before=daily()
            previous=before.read_bytes() if before.exists() else b""
            p=subprocess.run([str(home/"tests.exe"),*([name+".xml"] if name else []),"--smoke",*extra],
                              capture_output=True,timeout=15,cwd=test)
            assert p.returncode==(0 if ok else 1),(name,p.returncode,p.stderr)
            today=daily()
            data=before.read_bytes() if before.exists() else b""
            assert data.startswith(previous)
            added=data[len(previous):]
            if today!=before and today.exists(): added+=today.read_bytes()
            assert b"Session started" in added and b"[DEBUG]" in added,added[:256]
            assert ("[ERROR]" in added.decode("utf8")) == (not ok)
            assert not (test/"log").exists()
            if ok:
                expected=2 if "--multi" in extra else 1
                assert added.count(b"console.info:0 Page ready:")==expected,added[-500:]
                marker=b"gallary.js:0 Gallery ready:" if name in (None,"gallary","xp") else b"demo.js:0 Demo ready:"
                assert added.count(marker)==expected
                assert b"[INFO]" in p.stderr and b"[DEBUG]" in p.stderr and b"[ERROR]" not in p.stderr,p.stderr
            else:
                assert b"[ERROR]" in p.stderr,p.stderr
        # The default gallery must load without the helpers used by other samples.
        for asset in ("demo.css","demo.js"):
            (ui/asset).rename(test/asset)
        demo(None)
        gallery=(ui/"gallary.html").read_bytes()
        assert not (ui/"hello.html").exists()
        assert b'gallary.css' not in gallery and b'gallary.js' in gallery
        assert b'demo.css' not in gallery and b'demo.js' not in gallery
        assert b'<gallary>' not in gallery and b'id="gallery-title"' in gallery
        for file in ("gallary.xml", "gallary.zut"):
            source = (ui/file).read_bytes()
            assert not re.search(rb'<style\b|\s(?:style|class)\s*=', source)
        (ui/"gallary.html").unlink()
        for asset in ("demo.css","demo.js"):
            (test/asset).rename(ui/asset)
        print("Gallery without shared demo assets passed")
        for name in ("hello","controls","layout","overview","gallary"):
            demo(name)
            cache=ui/(name+".html")
            data=cache.read_bytes()
            stamp=cache.stat().st_mtime_ns
            assert (b"solver.js" in data)==(name in ("layout","overview","gallary"))
            assert b"__zionjsDispatch" not in data
            demo(name,["--alternate"])
            assert cache.stat().st_mtime_ns==stamp and cache.read_bytes()==data
            print(name,"cold + warm passed")
        # Start directly in Luna as well as switching to it from the default theme.
        source=(ui/"gallary.xml").read_text("utf8")
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
        from zut_source import read_zut
        components={node.attrib["name"] for f in (home/"zionjs/components").rglob("*.zut")
                    for node in read_zut(f).findall("template")}
        components.add("editbox-readonly")  # second demo of editbox, same template
        targets=re.findall(r'<tab target="sample-([a-z-]+)"',source)
        assert targets[0]=="all" and set(targets[1:])==components and len(targets)==len(components)+1
        (ui/"xp.xml").write_text(source.replace("<window ", '<window theme="winxp" ', 1),"utf8")
        demo("xp")
        assert b"zionjs/themes/winxp.css" in (ui/"xp.html").read_bytes()
        # This is a real WKE DOM check, including an app-local native tag override.
        local = ui/"components"
        local.mkdir(exist_ok=True)  # bin/tests/components may ship gallary.zut
        (local/"select.zut").write_text(
            '<?xml version="1.0" encoding="UTF-8"?><zui><template name="select" override="true"><section id="wrapped"><select @{attributes}>{{ children() }}</select></section></template></zui>', "utf8")
        (ui/"mixed.xml").write_text("""<window title="Mixed">
          <script><![CDATA[ZionJS.ready(function(){window.inlineReady=true;});]]></script>
          <script src="mixed.js"/><script src="demo.js"/>
          <vlayout>
            <div id="sentence">Click <strong>here</strong> then <pushbutton id="go">go</pushbutton>.</div>
            <editbox id="multi" multiline="true">Line 1</editbox>
            <editbox id="locked" readonly="true"/>
            <dropbox id="formats"><item value="a">A</item><item value="b" selected="true">B</item></dropbox>
            <select name="choice"><option>native</option></select>
            <html:select id="raw"><option>original</option></html:select>
            <gridbox id="data"><column title="Name"/><row><cell>Atlas</cell></row></gridbox>
            <pushbutton id="theme">Theme</pushbutton>
          </vlayout><statusbar id="status"/>
        </window>""","utf8")
        (ui/"mixed.js").write_text("""window.verifyDemo=function(){
            function q(selector){return document.querySelector(selector);}
            var go=q('#go'), clicked=false;
            go.onclick=function(){clicked=true;};
            go.click();
            return window.inlineReady && clicked && q('#sentence').textContent==='Click here then go.' &&
                q('#multi').value==='Line 1' && q('#locked').readOnly &&
                q('#formats').value==='b' && q('#wrapped select').name==='choice' &&
                !q('#wrapped #raw') && q('#raw').value==='original' &&
                q('#data tbody td').textContent==='Atlas';
        };""","utf8")
        demo("mixed")
        (local/"select.zut").unlink()
        print("Mixed WKE DOM, native select override and form behavior passed")
        demo("hello",["--multi"])
        cache=ui/"hello.html"
        original=cache.read_bytes()
        cache.write_bytes(b"corrupt")
        demo("hello")
        assert cache.read_bytes()==original
        for sample in ("hello","controls","layout","overview","gallary"):
            demo(sample,["--lang=en_US"])
        demo("hello",["--lang=fr_FR"])
        missing = ui/"zh_CN.xml"
        missing.rename(ui/"zh_CN.disabled")
        try:
            p=subprocess.run([str(home/"tests.exe"),"hello.xml","--lang=zh_CN","--smoke"],cwd=test,capture_output=True,timeout=15)
            assert p.returncode==0 and b"using en_US" in p.stderr,p.stderr
        finally:
            (ui/"zh_CN.disabled").rename(missing)
        print("English sample and unavailable language fallback passed")
        xml=ui/"hello.xml"
        xml.write_bytes(xml.read_bytes().replace(b"Hello",b"Changed"))
        demo("hello")
        assert b"Changed" in cache.read_bytes()
        for xml in ['<zui-window/>','<window><zui-pushbutton/></window>', '<window scripts="../other.js"/>',
                    '<window><autolayout fallback="hlayout"/></window>']:
            (ui/"bad.xml").write_text(xml)
            demo("bad",ok=False)
        print("Invalidation and error cases passed")
        print("Daily UTF-8 log append and failure logging passed")
        standalone(home)


def standalone(home):
    """Exercise just the runtime in a temporary copy, without tests.exe."""
    ui=home/"app"
    ui.mkdir()
    shutil.copyfile(Path(__file__).with_name("automatic.xml"),ui/"automatic.xml")
    (home/"zionjs/themes/ink.css").write_text("body {color:rgb(11,22,33)}")
    (ui/"badsize.xml").write_text('<window size="22%" />')
    (ui/"standalone.xml").write_text("""<window title="ABI" buttons="min|max|close" size="632x414"
        min="400x300" max="750x480" theme="ink">
      <script src="standalone.js"/>
      <vlayout>
        <hlayout height="48">
          <panel id="left"/>
          <hsplitter id="horizontal" width="10" min-width="40" max-width="180" initial-width="90"/>
          <panel/>
        </hlayout>
        <vlayout height="170">
          <panel id="upper"/>
          <vsplitter id="vertical" height="10" min-height="40" max-height="110" initial-height="80"/>
          <panel/>
        </vlayout>
        <static id="greeting" label="greet"/>
        <editbox id="draft" placeholder="greet" value="hello"
                 raw="attr:value" live="eval:this.value" missing="eval:data === undefined"/>
        <messagebox id="ask">
          <static>Keep</static>
          <pushbutton command="retry" label="Retry"/>
          <pushbutton command="cancel" label="Cancel"/>
        </messagebox>
        <checkbox id="pin" title="Pin" disabled="eval:data.locked" visible="attr:missing"/>
        <listbox id="records">
          <item><pushbutton field="name"/></item>
          <menubox>
            <item command="edit" title="Edit" visible="call:canOpen" checked="eval:data.done"
                  disabled="eval:this.getAttribute('invoke') === 'edit' &amp;&amp; data.locked">
              <script embed="true"><![CDATA[
                window.scopeRuns++;
                function canOpen(dom, data) {
                  return dom === this && data.count < 5 && data.hasProfile;
                }
              ]]></script>
            </item>
            <item command="create" title="Create" visible="call:canOpen">
              <script embed="true">function canOpen(dom, data) {return !data.hasProfile;}</script>
            </item>
            <separator/>
            <item command="always" title="Always" visible="attr:invoke" checked="call:globalCheck"/>
            <item command="broken" title="Broken" visible="call:fail">
              <script embed="true">function fail() {throw Error("local failure");}</script>
            </item>
            <item command="missing" title="Missing" visible="call:noSuchFunction"/>
            <item command="invalid" title="Invalid" visible="eval:("/>
            <item command="off" title="Never" visible="false"/>
            <item command="static" title="Static" checked="true" disabled="true"/>
          </menubox>
        </listbox>
      </vlayout>
    </window>""","utf8")
    (ui/"standalone.js").write_text("""
    var saved=null,initial;
    ZionJS.ready(function(){
        initial=ZT("greet");
        var zh=initial==="你好";
        if (ZT("button.ok")!==(zh?"确定":"OK") || ZT("button.cancel")!==(zh?"取消":"Cancel")) throw Error("Button defaults");
        ZI18N.init({"button.ok":"继续"});
        if (ZT("button.ok")!=="继续" || ZT("button.cancel")!==(zh?"取消":"Cancel")) throw Error("App dictionary");
        ZI18N.init({});
        console.debug("debug"); console.log("中文",{a:1}); console.info("info");
        console.warn("warning"); console.error("error");
        console.assert(true,"not sent"); console.assert(false,"failed");
        ZionJS.log("short");
        ZionJS.log("debug","progress 100% %s","check.js",12);
        ZionJS.log(1,"中文","check.js",13);
        ZionJS.log("WARNING","notice","check.js",14);
        ZionJS.log("error","test error","check.js",15);
        if (ZionJS.log("invalid","discard","check.js",16)) throw Error("bad log level");
        document.getElementById("draft").value="draft";
    });
    ZionJS.on("switch",function(){
        ZionJS.call("switch",{});
        ZionJS.call("language",["before",ZI18N.get("greet"),ZT("greet"),
            ZI18N.table("en_US").greet,ZI18N.get("missing","fallback"),
            ZI18N.get("blank","wrong"),initial]);
    });
    ZionJS.on("languageChanged",function(lang){
        var input=document.getElementById("draft");
        ZionJS.call("language",[lang,ZI18N.get("greet"),ZT("greet"),
            document.getElementById("greeting").textContent,input.placeholder,input.value]);
    });
    ZionJS.on("store",function(data){saved=data.value;});
    ZionJS.on("probe",function(n){ZionJS.call("ping",[n,saved,getComputedStyle(document.body,null).color]);});
    ZionJS.on("end",function(){ZionJS.call("destroy");});
    """,encoding="utf8")
    subprocess.run([sys.executable,str(Path(__file__).resolve()),"--abi",str(home)],check=True,cwd=home.parent,timeout=15)
if __name__=="__main__":
    if not __debug__: raise RuntimeError("Assertions required")
    if sys.argv[1:2]==["--abi"]: abi(Path(sys.argv[2]))
    elif sys.argv[1:2]==["--runtime"]: standalone(Path(sys.argv[2]).resolve())
    else: run(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(__file__).resolve().parents[1])
