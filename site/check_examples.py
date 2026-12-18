"""Run the published copy blocks against the local x64 Release DLL and WKE."""
import ctypes as c
import html
import os
from pathlib import Path
import re
import tempfile
import threading

root = Path(__file__).resolve().parents[1]
binary = root / "bin"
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
    assert len(parts) == (5 if intro else 6)
    reply = c.create_string_buffer(b"true")

    @handler
    def receive(window, method, args, opaque):
        if method == b"increment" and z.zionjsPostToWeb(window, b"count", b"1"):
            return c.addressof(reply)
        return None

    with tempfile.TemporaryDirectory(dir=binary) as temp:
        folder = Path(temp)
        components = folder / "components"
        components.mkdir()
        (components / "counter.zut").write_text(parts[1 if intro else 0], "utf8")
        if not intro:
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

            if intro:
                verify('$("#add").trigger("click").prop("disabled")')
                pump()
                verify('$("#total").text()==="1" && !$("#add").prop("disabled")')
            else:
                verify(parts[4] + '\na===$("#a").counter && a.value()===3 && b.value()===10 && $("#status").text()==="a = 3"')
                verify(parts[5] + '\nfresh!==a && fresh.value()===3 && b.value()===10')
                verify('ZUI.update($("#a"),{start:8}); fresh.value()===8 && b.value()===10')
        finally:
            assert z.zionjsDestroyWindow(window)
    print(page.relative_to(root), "WKE example passed")


for lang in ("", "zh"):
    for name in ("index.html", "components.html"):
        run(root / "build/pages" / lang / name)
