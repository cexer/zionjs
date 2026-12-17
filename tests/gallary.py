"""Capture only our Release window at 96 DPI. Publish curated examples to Pages."""
import shutil
import subprocess
import tempfile
import time
from contextlib import contextmanager
from pathlib import Path
from PIL import Image, ImageChops
from desktop import gui, root, window, user, capture, shots


@contextmanager
def opened(home, name, *args):
    process = subprocess.Popen([str(home/"tests.exe"),name,*args],cwd=home)
    try:
        for _ in range(120):
            hwnd=window(process.pid)
            if hwnd and gui.IsWindowVisible(hwnd):
                break
            assert process.poll() is None
            time.sleep(.05)
        else:
            raise TimeoutError(name)
        assert user.GetDpiForWindow(hwnd)==96
        time.sleep(.32)
        yield hwnd
    finally:
        hwnd=window(process.pid)
        if hwnd: gui.PostMessage(hwnd,16,0,0)
        assert process.wait(6)==0


def hit(h,x,y):
    a,b=gui.ClientToScreen(h,(x,y))
    return gui.SendMessage(h,0x84,0,((a&65535)|((b&65535)<<16)))


def frames():
    with tempfile.TemporaryDirectory(dir=root/"build") as tmp:
        home=Path(tmp)/"bin"
        shutil.copytree(root/"bin",home,ignore=shutil.ignore_patterns("log","*.html","*.pdb"))
        for i,(props,edge,top,bar) in enumerate([
                ('',10,2,1),
                ('buttons="" draggable="false" resizable="false"',1,1,1),
                ('buttons="close" resizable="0"',1,2,2),
                ('buttons="min|max" draggable="0"',10,1,1),
                ('buttons="close|min|max"',10,2,2)]):
            xml = '<zui-window size="500x360" '+props+'><zui-label>Frame</zui-label></zui-window>'
            (home/'tests/frame.xml').write_text(xml)
            with opened(home,'frame.xml') as h:
                assert hit(h,1,130)==edge and hit(h,120,7)==top and hit(h,120,16)==bar,props
                if bar==2: assert hit(h,484,12)==1
                if 'max' not in props:
                    gui.SendMessage(h,0x112,0xf030,0)
                    assert not user.IsZoomed(h)
                print('frame',i,props,'passed')


def mouse(h,x,y,kind='left'):
    for msg,flags in [(512,0)]+{'left':[(513,1),(514,0)],'right':[(516,2),(517,0)]}[kind]:
        gui.PostMessage(h,msg,flags,x|(y<<16))
    time.sleep(.20)


def escape(h):
    gui.PostMessage(h,256,27,0)
    gui.PostMessage(h,257,27,0)
    time.sleep(.14)


def gallery(lang,theme):
    dest=root/'build/pages/gallery'/lang
    dest.mkdir(parents=True,exist_ok=True)
    modern=theme=='default'
    args=['--lang='+lang]+(['--alternate'] if modern else [])
    with opened(root/'bin','gallary.xml',*args,'--preview-tip') as h:
        assert gui.GetClientRect(h)==(0,0,760,470)
        assert gui.SendMessage(h,0x7f,0,0) and gui.SendMessage(h,0x7f,1,0)
        def snap(key):
            name=theme+'-'+key+'.png'
            capture(h,name)
            shutil.copyfile(shots/name,dest/name)
            return Image.open(dest/name).convert('RGB')
        main=snap('main')
        assert any(rgb==(13,162,134) for count,rgb in main.crop((0,0,32,36)).getcolors(1152)), 'brand not painted'
        # Windows may issue a real mouse move under a stationary pointer as
        # the window opens. Re-hover the target after the initial frame.
        if gui.WindowFromPoint(gui.GetCursorPos()) == h:
            gui.PostMessage(h,0x200,0,190 | (400 << 16))
        time.sleep(.55)
        tip=snap('tooltip')
        assert ImageChops.difference(main,tip).getbbox()
        mouse(h,406,252 if modern else 211,'right')
        menu=snap('menu')
        assert ImageChops.difference(main,menu).crop((410,241,555,283)).getbbox()
        escape(h)
        mouse(h,87,401)
        modal=snap('confirm')
        assert ImageChops.difference(main,modal).crop((212,170,512,238)).getbbox()
        escape(h)
        mouse(h,125,114 if modern else 99)
        panes=snap('panes')
        assert ImageChops.difference(main,panes).crop((25,161,178,345)).getbbox()
        print(lang,theme,'gallery captured')


if __name__=='__main__':
    frames()
    for language in ('en_US','zh_CN'):
        for skin in ('win98','default'):
            gallery(language,skin)
