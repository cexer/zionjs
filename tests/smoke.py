"""Run against build.bat output or a relocated SDK. Standard library only."""
from pathlib import Path
import ctypes as c
import os
import subprocess
import sys
import tempfile
import shutil

def abi(bin_dir):
    # A third-party client using only the C ABI, without WKE or LuaJIT headers.
    with os.add_dll_directory(str(bin_dir)):
        z = c.CDLL(str(bin_dir / "zionjs.dll"))
    class Options(c.Structure):
        _fields_ = [("size", c.c_uint32), ("entry", c.c_char_p),
                    ("width", c.c_int), ("height", c.c_int), ("mw", c.c_int),
                    ("mh", c.c_int), ("classic", c.c_int),
                    ("callback", c.c_void_p), ("user", c.c_void_p)]
    ptr = c.c_void_p
    for name, result, args in [
        ("ZionCreate", ptr, [c.POINTER(Options)]), ("ZionVersion", c.c_uint32, []),
        ("ZionCacheState", c.c_char_p, [ptr]), ("ZionLastError", c.c_char_p, []),
        ("ZionGetHWND", ptr, [ptr]), ("ZionClose", c.c_int, [ptr]),
        ("ZionDestroy", c.c_int, [ptr]), ("ZionRun", c.c_int, [ptr]),
        ("ZionPost", c.c_int, [ptr,c.c_char_p,c.c_char_p])]:
        fn = getattr(z,name)
        fn.restype, fn.argtypes = result, args
    assert z.ZionVersion()==0x10000
    assert not z.ZionCreate(None) and z.ZionLastError()
    opts=Options(c.sizeof(Options),b"../outside.xml")
    assert not z.ZionCreate(c.byref(opts)) and z.ZionLastError()
    opts.entry=b"app/standalone.xml"
    h=z.ZionCreate(c.byref(opts))
    assert h, z.ZionLastError()
    assert z.ZionGetHWND(h) and z.ZionCacheState(h)==b"written"
    assert not z.ZionCreate(c.byref(opts))
    assert z.ZionPost(h,b"finish",b'{"close":true}')
    assert z.ZionRun(h)==0,z.ZionLastError()
    assert z.ZionDestroy(h)==1
    assert not z.ZionDestroy(h)
    print("C ABI and native event passed")

def run(root):
    with tempfile.TemporaryDirectory(prefix="ZionJS 移动测试 ") as directory:
        test = Path(directory)
        home = test / "bin"
        shutil.copytree(root / "bin",home,ignore=shutil.ignore_patterns("*.html","*.pdb","*-d.*"))
        assert all(f.suffix.lower()==".dll" or f.name in ("zion","tests","tests.exe") for f in home.iterdir())
        ui=home/"tests"
        def demo(name,extra=(),ok=True):
            p=subprocess.run([str(home/"tests.exe"),name+".xml","--smoke",*extra],
                              capture_output=True,timeout=15,cwd=test)
            assert p.returncode==(0 if ok else 1),(name,p.returncode,p.stderr)
        for name in ("hello","controls","layout"):
            demo(name)
            cache=ui/(name+".html")
            data=cache.read_bytes()
            stamp=cache.stat().st_mtime_ns
            assert (b"solver.js" in data)==(name=="layout")
            assert b"__zionDispatch" not in data
            demo(name,["--classic"])
            assert cache.stat().st_mtime_ns==stamp and cache.read_bytes()==data
            print(name,"cold + warm passed")
        cache=ui/"hello.html"
        original=cache.read_bytes()
        cache.write_bytes(b"corrupt")
        demo("hello")
        assert cache.read_bytes()==original
        xml=ui/"hello.xml"
        xml.write_bytes(xml.read_bytes().replace(b"Hello",b"Changed"))
        demo("hello")
        assert b"Changed" in cache.read_bytes()
        for xml in ['<zui-window><zui-missing/></zui-window>', '<zui-window scripts="../other.js"/>',
                    '<zui-window><zui-autolayout fallback="hlayout"/></zui-window>']:
            (ui/"bad.xml").write_text(xml)
            demo("bad",ok=False)
        print("Invalidation and error cases passed")
        standalone(home)


def standalone(home):
    """Exercise just the runtime in a temporary copy, without tests.exe."""
    ui=home/"app"
    ui.mkdir()
    (ui/"standalone.xml").write_text('<zui-window title="ABI" scripts="standalone.js"><zui-label>Hello</zui-label></zui-window>')
    (ui/"standalone.js").write_text('Zion.on("finish",function(x){if(x.close)Zion.call("windowCommand",{command:"close"});});')
    subprocess.run([sys.executable,str(Path(__file__).resolve()),"--abi",str(home)],check=True,cwd=home.parent,timeout=15)
if __name__=="__main__":
    if not __debug__: raise RuntimeError("Assertions required")
    if sys.argv[1:2]==["--abi"]: abi(Path(sys.argv[2]))
    elif sys.argv[1:2]==["--runtime"]: standalone(Path(sys.argv[2]).resolve())
    else: run(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(__file__).resolve().parents[1])
