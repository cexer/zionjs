"""Optional live UI check: Python 3, pywin32, Pillow. Close only the window we launch."""
from pathlib import Path
import ctypes
import time
import subprocess
import win32gui as gui
import win32process
import win32ui
from PIL import Image

root = Path(__file__).resolve().parents[1]
shots = root / "build" / "screens"
shots.mkdir(parents=True, exist_ok=True)
user = ctypes.windll.user32
user.SetProcessDPIAware()


def window(pid):
    found = []
    def visit(hwnd, unused):
        if (gui.GetClassName(hwnd) == "ZionJS.WkeHost" and
                win32process.GetWindowThreadProcessId(hwnd)[1] == pid):
            found.append(hwnd)
    gui.EnumWindows(visit, None)
    return found[0] if found else None


def capture(h, filename):
    _, _, w, height = gui.GetClientRect(h)
    dc = gui.GetDC(h)
    source = win32ui.CreateDCFromHandle(dc)
    mem = source.CreateCompatibleDC()
    bitmap = win32ui.CreateBitmap()
    try:
        bitmap.CreateCompatibleBitmap(source, w, height)
        mem.SelectObject(bitmap)
        assert user.PrintWindow(h, mem.GetSafeHdc(), 1)
        im = Image.frombytes("RGB", (w, height), bitmap.GetBitmapBits(True), "raw", "BGRX")
        im.save(shots / filename)
        assert im.getcolors(16) is None
    finally:
        mem.DeleteDC()
        source.DeleteDC()
        gui.ReleaseDC(h, dc)
        gui.DeleteObject(bitmap.GetHandle())


for name in ["hello", "controls", "layout"]:
    for alternate in [False, True]:
        args = [str(root/"bin/tests.exe"), name+".xml"] + (["--alternate"] if alternate else [])
        p = subprocess.Popen(args, cwd=root/"build")
        key = name + ("-default" if alternate else "-win98")
        try:
            for i in range(100):
                h = window(p.pid)
                if h and gui.IsWindowVisible(h):
                    break
                assert p.poll() is None
                time.sleep(.05)
            else:
                raise RuntimeError(key+" did not open")
            time.sleep(.22)
            capture(h, key+".png")
            gui.SetWindowPos(h, 0, 0, 0, 640, 410, 0x16)
            time.sleep(.18)
            capture(h, key+"-small.png")
            print(key, p.pid, gui.GetWindowText(h))
        finally:
            h = window(p.pid)
            if h and p.poll() is None:
                gui.PostMessage(h, 0x10, 0, 0)
            assert p.wait(5) == 0
