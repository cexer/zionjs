"""Exercise the x64 Sources UI at 96 DPI on a non-input desktop."""
from pathlib import Path
import subprocess
import sys
import time
import traceback

from devtools_desktop import desktop, isolated, root, user


def test(attached):
    from desktop import capture, gui, win32process, shots, Image
    args = ["tests.exe", "debug/debug.xml"] if attached else ["zdevtools.exe", "tests/debug/debug.xml"]
    home = root / "bin"
    app = subprocess.Popen([str(home / args[0]), args[1]], cwd=home)

    def window(title, old=None):
        for _ in range(80):
            h = gui.FindWindow("ZionJSWkeHost", title)
            if h and h != old and win32process.GetWindowThreadProcessId(h)[1] == app.pid:
                return h
            assert app.poll() is None
            time.sleep(.05)
        raise AssertionError(title)

    def click(h, x, y):
        assert win32process.GetWindowThreadProcessId(h)[1] == app.pid
        # Mouse-up can stay on the target's stack until the client resumes it.
        for message, flags in [(512, 0), (513, 1), (514, 0)]:
            gui.PostMessage(h, message, flags, x | (y << 16))
        time.sleep(.25)

    def key(h, code):
        assert win32process.GetWindowThreadProcessId(h)[1] == app.pid
        gui.PostMessage(h, 256, code, 1)
        gui.PostMessage(h, 257, code, 0xc0000001)
        time.sleep(.25)

    def expect(name, line):
        path = "debug-" + name + ".png"
        for _ in range(12):
            capture(panel, path)
            with Image.open(shots / path) as image:
                found = [i for i in range(1, 27) if image.getpixel((668, 144 + 21*(i-1))) == (255, 240, 171)]
            if found == ([line] if line else []):
                print(name, "line", line, flush=True)
                return
            time.sleep(.12)
        raise AssertionError((name, line, found))

    try:
        target = window("Script laboratory")
        time.sleep(.5)
        if attached:
            gui.PostMessage(target, 256, 123, 1)
            gui.PostMessage(target, 257, 123, 1)
        panel = window("ZionJS DevTools")
        assert user.GetDpiForWindow(panel) == 96
        position = gui.GetWindowRect(panel)
        gui.SetWindowPos(panel, 0, 0, 0, 1080, 770, 22)
        time.sleep(.6)
        if attached:
            key(panel, 123)  # F12 in DevTools switches to Sources.
        else:
            click(panel, 86, 40)
        time.sleep(.6)
        for name, file_y, line, button in [
            ("file", 196, 4, 32), ("inline", 170, 21, 99),
            ("embed", 170, 12, 224), ("component", 221, 17, 156)
        ]:
            click(panel, 60, file_y-25)
            if name == "file":
                click(panel, 355, 144 + 21*(line-1))
                key(panel, 120)  # F9
            else:
                click(panel, 270, 144 + 21*(line-1))
            click(target, 150, button)
            expect(name, line)
            if name == "file":
                key(target, 121)  # F10 from paused target
                expect("step", 5)
            key(panel, 116)  # F5
            expect("resume", None)
        click(panel, 270, 144 + 21*5)
        click(panel, 133, 80)
        expect("lua", 6)
        key(panel, 122)  # F11
        expect("lua-step", 7)
        key(target, 116)  # F5
        expect("lua-end", None)
        # Keep the Lua breakpoint and add one inside the JS ready callback.
        click(panel, 60, 171)
        click(panel, 255, 165)
        click(panel, 214 if attached else 313, 40)
        expect("render", 6)
        key(panel, 116)
        expect("startup", 2)
        click(panel, 255, 165)  # The same line also declares the click handler.
        key(panel, 116)
        time.sleep(.8)
        if not attached:
            target = window("Script laboratory", target)
        expect("startup-end", None)
        click(target, 150, 32)
        expect("rebound" if not attached else "repeat", 4)
        # The original report involved two structural tags and a Lua-bearing option.
        if attached:
            click(panel, 64, 115)
            for ch in "dropbox.zut":
                gui.SendMessage(panel, 258, ord(ch), 1)
            time.sleep(.25)
            click(panel, 60, 145)
            click(panel, 270, 144 + 21*14)
            click(panel, 343, 144 + 21*16)
            key(panel, 120)
            click(panel, 270, 144 + 21*17)
            capture(panel, "debug-dropbox.png")
            with Image.open(shots / "debug-dropbox.png") as image:
                red = [n for n in range(1, 22) if image.getpixel((245,144+21*(n-1))) == (179,57,53)]
            assert red == [18], red
            print("dropbox.zut rejects lines 15 and 17, accepts line 18")
            click(panel, 270, 144 + 21*17)
        x,y,right,bottom = position
        gui.SetWindowPos(panel, 0, x, y, right-x, bottom-y, 20)
        gui.PostMessage(panel, 16, 0, 0)
        for _ in range(50):
            if not gui.IsWindow(panel):
                break
            time.sleep(.06)
        assert not gui.IsWindow(panel)
        if attached:
            assert gui.IsWindow(target)
            gui.PostMessage(target, 16, 0, 0)
        assert app.wait(4) == 0
    finally:
        if app.poll() is None:
            app.terminate()
            app.wait(5)


if __name__ == "__main__":
    assert __debug__
    if sys.argv[1:2] != ["--child"]:
        isolated(__file__)
    else:
        name = sys.argv[2]
        assert name.startswith("ZionDevTest") and desktop() == name
        with (root/"build"/(name+".txt")).open("w", encoding="utf8") as log:
            sys.stdout = sys.stderr = log
            try:
                test(True)
                test(False)
            except Exception:
                traceback.print_exc()
                sys.exit(1)
