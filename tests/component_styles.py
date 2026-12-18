"""Exercise explicit CSS dependencies in a relocated Release SDK and live WKE document."""
import tempfile
import threading
from pathlib import Path


def verify_styles(z, home, create, opaque, wke):
    for css in [home/"zionjs/ui.css", *(home/"zionjs/themes").glob("*.css")]:
        if css.stem in ("ui","win98","modern","winxp"):
            assert ".zui-" not in css.read_text("utf8"),css
    with tempfile.TemporaryDirectory(dir=home) as directory:
        app = Path(directory)
        folder = app/"components/badge"
        folder.mkdir(parents=True)
        entry = (app.name+"/app.xml").encode()
        (app/"app.xml").write_text("""<window buttons="close">
          <style src="app.css"/>
          <badge id="one" class="badge"/><badge id="two" class="badge"/><input id="draft" value="keep"/>
        </window>""")
        (app/"app.css").write_text("#two { color:rgb(10,11,12) }")
        (folder/"badge.css").write_text(".badge { color:rgb(1,2,3) }")
        (folder/"badge.win98.css").write_text(".badge { color:rgb(4,5,6) }")
        definition = folder/"badge.zut"
        source = """<zui>
          <style for="badge" src="badge.css"/>
          <style for="badge" src="badge.css"/>
          <style for="badge" theme="win98" src="badge.win98.css"/>
          <style for="badge" theme="winxp" src="missing.css"/>
          <style for="unused" src="never.css"/>
          <template name="badge"><span @{attributes}>OK</span></template>
          <template name="unused"><i></i></template>
        </zui>"""
        for bad in ('<style for="badge">span { color:red }</style>',
                    '<style for="badge" src="badge.js"/>',
                    '<style for="badge" src="../../outside.css"/>',
                    '<style for="badge" theme="../bad" src="badge.css"/>',
                    '<style for="unknown" src="badge.css"/>'):
            definition.write_text(source.replace("<zui>", "<zui>"+bad))
            assert not z.zionjsParseTemplateFile(entry), bad
        definition.write_text(source)
        html=z.zionjsParseTemplateFile(entry)
        assert html, z.zionjsGetLastError()
        assert html.count(b"components/badge/badge.css")==1 and b"never.css" not in html
        assert b"gridbox.css" not in html and b"slider.css" not in html
        assert html.index(b"zionjs/ui.css") < html.index(b"badge.css") < html.index(b"themes/win98.css") < html.index(b"app.css")
        assert b'zui-init="badge"' not in html
        for attempt in range(2):
            if attempt:
                (folder/"badge.win98.css").write_text(".badge { color:rgb(7,8,9) }")
            win=create(entry,opaque)
            assert win,z.zionjsGetLastError()
            try:
                timer=threading.Timer(.12,z.zionjsQuitLoop)
                timer.start()
                try:
                    assert z.zionjsRunLoop()==0
                finally:
                    timer.join()
                view=z.zionjsGetWebView(win)

                def check(script):
                    result=wke.wkeRunJS(view,script.encode())
                    assert wke.wkeJSIsTrue(wke.wkeGlobalExec(view),result),script

                initial="rgb(7, 8, 9)" if attempt else "rgb(4, 5, 6)"
                check('$("#one").css("color")==="'+initial+'" && $("#two").css("color")==="rgb(10, 11, 12)"')
                check("""$("body").addClass("app-state"); window.before=$("#draft")[0];
                    ZUI.theme("modern"); ZUI.theme()==="modern" && $("body").hasClass("app-state") &&
                    $("#one").css("color")==="rgb(1, 2, 3)" && $("#two").css("color")==="rgb(10, 11, 12)" """)
                check("""(function(){
                    try { ZUI.theme("winxp"); } catch(e) {
                        return ZUI.theme()==="modern" && $("#one").css("color")==="rgb(1, 2, 3)";
                    }
                    return false;
                })()""")
                check('ZUI.theme("win98"); $("#one").css("color")==="'+initial+'" && before===$("#draft")[0]')
            finally:
                assert z.zionjsDestroyWindow(win)
    print("Component CSS: order, dedup, lazy theme reads, failed switch, cache reload, state passed",flush=True)
