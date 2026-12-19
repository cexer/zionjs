"""Run the published copy blocks against the local x64 Release DLL and WKE."""
import ctypes as c
import html
import json
import os
from pathlib import Path
import re
import tempfile
import threading
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
theme_probe = sys.argv[1:2] == ["--theme-probe"]
binary = Path(sys.argv[2]) if theme_probe else root / "bin"
ptr, string = c.c_void_p, c.c_char_p
handler = c.CFUNCTYPE(ptr, ptr, string, string, ptr)


class Options(c.Structure):
    _fields_ = [("size", c.c_uint32), ("entry", string), ("call", handler),
                ("opaque", ptr), ("console", ptr), ("preview", c.c_int32)]


with os.add_dll_directory(str(binary)):
    z = c.CDLL(str(binary / "zionjs.dll"))
    wke = c.CDLL(str(binary / "wke.dll"))
for lib, name, result, args in [
    (z, "zionjsCreateWindow", ptr, [c.POINTER(Options)]),
    (z, "zionjsGetWebView", ptr, [ptr]),
    (z, "zionjsDestroyWindow", c.c_int, [ptr]),
    (z, "zionjsPostToWeb", c.c_int, [ptr,string,string]),
    (z, "zionjsGetLastError", string, []),
    (wke, "wkeRunJS", c.c_longlong, [ptr,string]),
    (wke, "wkeGlobalExec", ptr, [ptr]),
    (wke, "wkeJSIsTrue", c.c_bool, [ptr,c.c_longlong]),
]:
    fn = getattr(lib, name)
    fn.restype, fn.argtypes = result, args


def pump():
    timer = threading.Timer(0.15, z.zionjsQuitLoop)
    timer.start()
    try:
        assert z.zionjsRunLoop() == 0
    finally:
        timer.join()


def run(page):
    parts = [html.unescape(x) for x in re.findall(
        r"<button>[^<]+</button><span>(.*?)</span>", page.read_text("utf8"), re.S)]
    intro = page.stem == "index"
    menu = page.stem == "root"
    if menu:
        parts = [html.unescape(x) for x in re.findall(
            r"<button>[^<]+</button><span>(.*?)</span>",
            page.read_text("utf8").split('<section class="lesson">')[1].split('</section>')[0], re.S)]
        assert len(parts) == 7
    else:
        assert len(parts) == (4 if intro else 17)
        if intro:
            for part, name in zip(parts, ("app.xml", "counter.zut", "app.js", "main.c")):
                expected = (root / "examples/counter" / name).read_text("utf8").replace("\r\n", "\n").strip()
                assert part.replace("\r\n", "\n").strip() == expected, name
    reply = c.create_string_buffer(b"true")

    @handler
    def receive(window, method, args, opaque):
        if method == b"js-add" and z.zionjsPostToWeb(window, b"native-count", b"1"):
            return c.addressof(reply)
        return None

    with tempfile.TemporaryDirectory(dir=binary) as temp:
        folder = Path(temp)
        if menu:
            (folder / "app.xml").write_text(parts[-2], "utf8")
            (folder / "jobs.js").write_text(parts[-1], "utf8")
        else:
            components = folder / "components" / "counter"
            components.mkdir(parents=True)
            if intro:
                (folder / "app.xml").write_text(parts[0], "utf8")
                (components / "counter.zut").write_text(parts[1], "utf8")
                (folder / "app.js").write_text(parts[2], "utf8")
            else:
                (components / "counter.zut").write_text(parts[0], "utf8")
                (components / "counter.js").write_text(parts[1], "utf8")
                (folder / "app.xml").write_text(parts[2], "utf8")
                (folder / "app.js").write_text(parts[3], "utf8")
        opts = Options(c.sizeof(Options), (folder.name + "/app.xml").encode(), receive)
        window = z.zionjsCreateWindow(c.byref(opts))
        assert window, (page, z.zionjsGetLastError())
        try:
            pump()
            view = z.zionjsGetWebView(window)

            def verify(code):
                result = wke.wkeRunJS(view, code.encode())
                assert wke.wkeJSIsTrue(wke.wkeGlobalExec(view), result), (page,code)

            if menu:
                verify('$("#jobs .zui-listitem").length===2')
                for index in (0,1,0):
                    verify('$("#jobs .zui-listitem").eq(%d).trigger($.Event("contextmenu",'
                           '{clientX:20,clientY:20})); $("#menu button").length===1 && '
                           '$("#menu button").attr("invoke")==="run" && '
                           '$("#menu button").prop("disabled")===%s && '
                           '$("#menu button i").prop("hidden")===%s' %
                           (index, json.dumps(bool(index)), json.dumps(bool(index))))
            elif intro:
                verify('$("#add").text().trim()==="+1" && $("#total").text()==="0"')
                verify('$("#add").trigger("click"); true')
                pump()
                verify('$("#total").text()==="1"')
            else:
                verify(parts[4] + '\na===$("#a").counter && a.value()===3 && b.value()===10 && $("#status").text()==="a = 3"')
                verify('$("#a").prop("disabled")===true && $("#b").prop("disabled")===false')
                expected = ["true","0 / 10","a = 7","px","[3] / [10] / 1","true","true","0","2","A / B"]
                for snippet, value in zip(parts[5:15], expected):
                    verify('ZUI.update($("#a"),{start:2}); ZUI.update($("#b"),{start:10}); ZUI.counter.clicks=0; true')
                    verify('(function(){var original=ZionJS.log, output=[];'
                           'ZionJS.log=function(s){output.push(s);return original(s);};'
                           'try {\n' + snippet + '\n} finally {ZionJS.log=original;}'
                           'return output.length===1 && output[0]===' + json.dumps(value) + ';})()')
                print(len(expected), "runtime snippets passed")
                verify(parts[15] + '\nfresh!==a && fresh.value()===3 && b.value()===10')
                verify('ZUI.update($("#a"),{start:8}); fresh.value()===8 && b.value()===10')
                verify('ZUI.update($("#a"),{start:2}); ZUI.update($("#b"),{start:10}); ZUI.counter.clicks=0; true')
                verify('(function(){var original=ZionJS.log, output=[];'
                       'ZionJS.log=function(s){output.push(s);return original(s);};'
                       'try {\n' + parts[16] + '\n} finally {ZionJS.log=original;}'
                       'return output.length===1 && output[0]==="3 / true / 10 / false";})()')
        finally:
            assert z.zionjsDestroyWindow(window)
    print(page.relative_to(root), "WKE example passed")


def run_theme():
    # Only the child process loads the DLL from the disposable SDK.
    options = Options(c.sizeof(Options), b"ink.xml")
    window = z.zionjsCreateWindow(c.byref(options))
    assert window, z.zionjsGetLastError()
    try:
        pump()
        view = z.zionjsGetWebView(window)
        script = b"""(function(){
            var save=$(".primary")[0];
            function ink() {
                return ZUI.theme()==="ink" &&
                    $("body").css("background-color")==="rgb(238, 247, 245)" &&
                    $(save).css("background-color")==="rgb(18, 88, 79)";
            }
            if (!ink()) return false;
            ZUI.theme("modern");
            if ($(save).css("background-color")!=="rgb(255, 255, 255)") return false;
            ZUI.theme("ink");
            return ink() && save===$(".primary")[0];
        })()"""
        result = wke.wkeRunJS(view, script)
        assert wke.wkeJSIsTrue(wke.wkeGlobalExec(view), result)
    finally:
        assert z.zionjsDestroyWindow(window)


def check_theme(page):
    blocks = [html.unescape(x) for x in re.findall(
        r"<button>[^<]+</button><span>(.*?)</span>", page.read_text("utf8"), re.S)]
    grid, base, declaration, override, xml = blocks
    assert grid in (binary/"zionjs/components/gridbox/gridbox.zut").read_text("utf8").replace(
        "\n  <style", "\n<style")
    with tempfile.TemporaryDirectory() as tmp:
        sdk = Path(tmp)
        for dll in binary.glob("*.dll"):
            shutil.copyfile(dll, sdk/dll.name)
        shutil.copytree(binary/"zionjs", sdk/"zionjs")
        (sdk/"zionjs/themes/ink.css").write_text(base, "utf8")
        button = sdk/"zionjs/components/pushbutton"
        zut = button/"pushbutton.zut"
        zut.write_text(zut.read_text("utf8").replace("<zui>", "<zui>\n  "+declaration, 1), "utf8")
        (button/"pushbutton.ink.css").write_text(override, "utf8")
        (sdk/"ink.xml").write_text(xml, "utf8")
        subprocess.run([sys.executable, "-B", str(Path(__file__).resolve()),
                        "--theme-probe", str(sdk)], cwd=sdk, check=True, timeout=15)
    print(page.relative_to(root), "ink/modern/ink WKE example passed")


if theme_probe:
    run_theme()
else:
    for lang in ("", "zh"):
        for name in ("index.html", "components.html", "root.html"):
            run(root / "build/pages" / lang / name)
        check_theme(root / "build/pages" / lang / "themes.html")
