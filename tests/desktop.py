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
        if (gui.GetClassName(hwnd) == "ZionJSWkeHost" and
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
        assert user.PrintWindow(h, mem.GetSafeHdc(), 3 if gui.GetWindowLong(h,-20) & 0x80000 else 1)
        im = Image.frombytes("RGB", (w, height), bitmap.GetBitmapBits(True), "raw", "BGRX")
        im.save(shots / filename)
        assert im.getcolors(16) is None
    finally:
        mem.DeleteDC()
        source.DeleteDC()
        gui.ReleaseDC(h, dc)
        gui.DeleteObject(bitmap.GetHandle())


if __name__ == "__main__":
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
                if name=="hello" and user.GetDpiForWindow(h)==96:
                    # Toggle the language via the actual sample button on our own window.
                    for suffix in ("en","zh"):
                        assert window(p.pid)==h
                        pos=180 | ((348 if alternate else 355)<<16)
                        for message,flags in ((0x200,0),(0x201,1),(0x202,0)):
                            gui.PostMessage(h,message,flags,pos)
                        time.sleep(.2)
                        capture(h,key+"-"+suffix+".png")
                    with Image.open(shots/(key+"-small.png")) as zh, Image.open(shots/(key+"-en.png")) as en, Image.open(shots/(key+"-zh.png")) as back:
                        area=(15,61,395,117)
                        assert zh.crop(area).tobytes()!=en.crop(area).tobytes()
                        assert zh.crop(area).tobytes()==back.crop(area).tobytes()
                print(key, p.pid, gui.GetWindowText(h))
            finally:
                h = window(p.pid)
                if h and p.poll() is None:
                    gui.PostMessage(h, 0x10, 0, 0)
                assert p.wait(5) == 0
