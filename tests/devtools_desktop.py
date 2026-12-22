"""Exercise the actual inspector on a private desktop. Never switch the input desktop."""
import ctypes as c
from pathlib import Path
import os
import subprocess
import sys
import tempfile
import struct
import time
import win32event
import win32process as wp

root = Path(__file__).resolve().parents[1]
user = c.WinDLL("user32", use_last_error=True)
user.CreateDesktopW.restype = user.GetThreadDesktop.restype = c.c_void_p
user.CloseDesktop.argtypes = [c.c_void_p]


def desktop():
    handle = user.GetThreadDesktop(c.windll.kernel32.GetCurrentThreadId())
    buf = c.create_unicode_buffer(256)
    assert user.GetUserObjectInformationW(c.c_void_p(handle), 2, buf, c.sizeof(buf), None)
    return buf.value


def isolated(script=__file__):
    name = "ZionDevTest" + str(os.getpid())
    handle = user.CreateDesktopW(name, None, None, 0, 0x1ff, None)
    assert handle and desktop() != name
    try:
        info = wp.STARTUPINFO()
        info.lpDesktop = "WinSta0\\" + name
        args = [sys.executable, "-B", str(Path(script).resolve()), "--child", name]
        if len(sys.argv)>1:
            args.append(str(Path(sys.argv[1]).resolve()))
        proc, thread, pid, tid = wp.CreateProcess(None, subprocess.list2cmdline(args), None, None,
            False, 0x08000000, None, str(root), info)
        assert win32event.WaitForSingleObject(proc, 60000) == 0
        log = root / "build" / (name + ".txt")
        if log.exists():
            print(log.read_text(encoding="utf8"))
        assert wp.GetExitCodeProcess(proc) == 0
    finally:
        user.CloseDesktop(handle)


def run():
    import win32gui as gui
    with tempfile.TemporaryDirectory(dir=root/"build") as temp:
        file = Path(temp)/"window.xml"
        css = Path(temp)/"test.css"
        def replace(xml):
            tmp = file.with_suffix(".tmp")
            tmp.write_text(xml, encoding="utf8")
            os.replace(tmp, file)
        def document(name):
            return '<window buttons="close" title="'+name+'"><style src="test.css"/><div>Preview</div></window>'
        css.write_text("body{color:red}")
        replace(document("First"))
        app = subprocess.Popen([str(root/"bin/zdevtools.exe")], cwd=root/"bin")
        def windows():
            items = {}
            def visit(h, unused):
                if (wp.GetWindowThreadProcessId(h)[1] == app.pid and
                        gui.GetClassName(h) == "ZionJSWkeHost" and gui.IsWindowVisible(h)):
                    items[gui.GetWindowText(h)] = h
            h = 0
            while True:
                h = gui.FindWindowEx(0, h, "ZionJSWkeHost", None)
                if not h:
                    break
                visit(h, None)
            return items
        def drop(h, entry):
            assert h in windows().values()
            data = struct.pack("<IiiII",20,0,0,0,1)+(str(entry)+"\0\0").encode("utf-16le")
            kernel = c.windll.kernel32
            kernel.GlobalAlloc.restype = kernel.GlobalLock.restype = c.c_void_p
            kernel.GlobalLock.argtypes = kernel.GlobalUnlock.argtypes = [c.c_void_p]
            memory = kernel.GlobalAlloc(0x2042,len(data))
            address = kernel.GlobalLock(memory)
            assert address
            c.memmove(address,data,len(data))
            kernel.GlobalUnlock(memory)
            gui.PostMessage(h,0x233,memory,0)

        def wait(title, previous=None):
            for _ in range(100):
                assert app.poll() is None, app.returncode
                h = windows().get(title)
                if h and h != previous:
                    return h
                time.sleep(.06)
            raise AssertionError((title, windows()))
        try:
            panel = wait("ZionJS DevTools")
            time.sleep(.6)
            assert list(windows()) == ["ZionJS DevTools"], windows()
            position = gui.GetWindowRect(panel)
            drop(panel, file)
            first = wait("First")
            assert gui.GetWindowRect(panel) == position
            print("Empty start and stable inspector placement passed")
            replace("<window>")
            time.sleep(.75)
            assert windows().get("First") == first
            replace(document("Second"))
            second = wait("Second")
            assert first != second
            css.write_text("body{color:green}")
            third = wait("Second", second)
            replace('<window title="Broken"><script>throw new Error("test")</script></window>')
            time.sleep(.85)
            assert windows().get("Second") == third, windows()
            replace(document("Recovered"))
            wait("Recovered")
            assert not file.with_suffix(".html").exists()
            drop(panel, root/"bin/tests/gallary.xml")
            wait("ZionJS")
            if len(sys.argv)>3:
                drop(panel, Path(sys.argv[3]))
                wait("ZTrayIt")
                print("ZTrayIt HDROP and sibling mock.json passed")
            gui.PostMessage(panel, 16, 0, 0)
            assert app.wait(4) == 0
            print("XML atomic save, CSS watch, invalid XML and JS recovery, close passed")
            app = subprocess.Popen([str(root/"bin/tests.exe")], cwd=root/"bin")
            target = wait("ZionJS")
            def f12():
                gui.SendMessage(target, 0x100, 0x7b, 1)
                gui.SendMessage(target, 0x101, 0x7b, 1)
                return wait("ZionJS DevTools")
            panel = f12()
            assert gui.GetWindowRect(panel) == position
            assert f12() == panel and windows().get("ZionJS") == target
            gui.PostMessage(panel, 16, 0, 0)
            for _ in range(60):
                if not gui.IsWindow(panel):
                    break
                time.sleep(.05)
            assert not gui.IsWindow(panel) and windows() == {"ZionJS": target}
            panel = f12()
            gui.PostMessage(target, 16, 0, 0)
            assert app.wait(4) == 0 and not gui.IsWindow(panel)
            print("F12 reuse, placement, independent close and target shutdown passed")
        finally:
            if app.poll() is None:
                app.terminate()
                app.wait(5)


if __name__ == "__main__":
    assert __debug__
    if sys.argv[1:2] != ["--child"]:
        isolated()
    else:
        name = sys.argv[2]
        assert name.startswith("ZionDevTest") and desktop() == name
        with (root/"build"/(name+".txt")).open("w", encoding="utf8") as log:
            sys.stdout = sys.stderr = log
            try:
                run()
            except Exception:
                import traceback
                traceback.print_exc()
                sys.exit(1)
