"""Deliver real HDROP messages to our own tests.exe only (pywin32)."""
import ctypes as c
import struct
import subprocess
import tempfile
import time
from pathlib import Path
import win32gui as gui
import win32process

bin_dir=Path(__file__).resolve().parents[1]/"bin"
kernel=c.windll.kernel32
kernel.GlobalAlloc.restype=kernel.GlobalLock.restype=c.c_void_p
kernel.GlobalLock.argtypes=kernel.GlobalUnlock.argtypes=[c.c_void_p]


def windows():
    result={}
    def enum(h,_):
        if (gui.GetClassName(h)=="ZionJSWkeHost" and gui.IsWindowVisible(h)
                and win32process.GetWindowThreadProcessId(h)[1]==child.pid):
            result[h]=gui.GetWindowText(h)
    try:
        gui.EnumWindows(enum,None)
    except gui.error as error:
        # An isolated desktop can be empty while the host starts.
        if error.winerror != 122: raise
    return result


def drop(h,*files):
    assert h in windows()
    data=struct.pack("<IiiII",20,0,0,0,1)+("\0".join(map(str,files))+"\0\0").encode("utf-16le")
    handle=kernel.GlobalAlloc(0x2042,len(data))
    buf=kernel.GlobalLock(handle)
    assert buf
    c.memmove(buf,data,len(data))
    kernel.GlobalUnlock(handle)
    gui.PostMessage(h,0x233,handle,0)
    time.sleep(.35)


with tempfile.TemporaryDirectory(prefix="窗口 预览 ") as temp:
    base=Path(temp)
    valid=base/"问候.XML"
    valid.write_text('''<window title="Preview" buttons="close">
      <style src="local.css"/><script src="local.js"/>
      <pushbutton>OK</pushbutton>
    </window>''',encoding="utf8")
    (base/"local.css").write_text('button {color:blue}')
    (base/"local.js").write_text('ZionJS.ready(function(){ZionJS.log("info","drop-script-ok");});')
    cache=valid.with_suffix(".html")
    cache.write_text("do not overwrite")
    bad=base/"wrong.xml"
    other=base/"not.txt"
    other.write_bytes(valid.read_bytes())
    child=subprocess.Popen([str(bin_dir/"tests.exe")],cwd=base)
    try:
        for _ in range(100):
            if windows():break
            time.sleep(.04)
        original,=windows()
        for xml in ["<zui-window/>", "<Lang><window/></Lang>","<window>",'<window><script src="absent.js"/></window>']:
            bad.write_text(xml)
            drop(original,bad,other)
            assert list(windows())==[original]
        drop(original,other,valid)
        print(windows(),flush=True)
        preview,=[h for h,t in windows().items() if t=="Preview"]
        assert cache.read_text()=="do not overwrite"
        drop(original,bin_dir/"zionjs/devtools/inspector.xml")
        for _ in range(50):
            if "ZionJS DevTools" in windows().values(): break
            time.sleep(.05)
        inspector,=[h for h,t in windows().items() if t=="ZionJS DevTools"]
        gui.PostMessage(inspector,16,0,0)
        time.sleep(.2)
        assert original in windows() and preview in windows()
        print("DevTools opens as a preview without a debugger host")
        gui.PostMessage(original,16,0,0)
        time.sleep(.2)
        assert list(windows())==[preview]
        drop(preview,valid)
        assert len(windows())==2
        for file in (bin_dir/"log").glob("tests-*.log"):
            messages=[line for line in file.read_text(encoding="utf8").splitlines()
                      if "[%d:"%child.pid in line and "drop-script-ok" in line]
            if len(messages)>=2: break
        else: raise AssertionError("local script did not execute")
        print("Drop: root, extension, adjacent files, memory-only, repeated previews passed")
    finally:
        for h in windows():gui.PostMessage(h,16,0,0)
        assert child.wait(6)==0
