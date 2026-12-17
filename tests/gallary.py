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


def layered_corners():
    """96-DPI desktop probe. Test hit-through using only our own window."""
    with opened(root/'bin','overview.xml','--lang=zh_CN') as h:
        def check(layered):
            time.sleep(.3)
            assert bool(gui.GetWindowLong(h,-20) & 0x80000) == layered
            if layered:
                left,top,right,bottom = gui.GetWindowRect(h)
                for x in (left,right-1):
                    assert gui.WindowFromPoint((x,top)) != h
                    assert gui.WindowFromPoint((x,bottom-1)) == h
                assert gui.WindowFromPoint((left+10,top+10)) == h
        gui.SetWindowPos(h,-1,0,0,0,0,0x13)
        check(False)
        mouse(h,675,47)
        check(True)
        gui.SetWindowPos(h,0,0,0,810,540,0x16)
        check(True)
        gui.ShowWindow(h,3)
        check(False)
        gui.ShowWindow(h,9)
        check(True)
        mouse(h,730,55)
        check(False)
        print("XP layered corners, resize, maximize, restore and theme switch passed")


def gallery(lang,theme,home,*,cover_only=False):
    """Use the interactive gallery for the cover and compact scenes for detail crops."""
    args=['--lang='+lang]
    for name in ('gallary','overview'):
        xml=Path('tests')/(name+'.xml')
        source=(root/'bin'/xml).read_text('utf8')
        if theme=='winxp':
            # Place a white matte under the translucent window edge inside the
            # captured document, so no desktop pixels enter the published PNG.
            source=source.replace('<style src="demo.css"/>','<style src="demo.css"/><style>html {background:white}</style>')
        (home/xml).write_text(source.replace('<zui-window ',f'<zui-window theme="{theme}" ',1),'utf8')
    # Schedule hover after the clean capture, even on slow compositors.
    preview=home/'tests/overview.js'
    script=(root/'bin/tests/overview.js').read_text('utf8')
    preview.write_text(script.replace('target.dispatchEvent(event);','setTimeout(function () {target.dispatchEvent(event);}, 600);'),'utf8')
    dest=root/'build/pages/gallery'/lang
    dest.mkdir(parents=True,exist_ok=True)
    with opened(home,'gallary.xml',*args) as h:
        assert gui.GetClientRect(h)==(0,0,1140,680)
        dy={'win98':0, 'winxp':8, 'default':15}[theme]
        mouse(h,276,350+dy)
        mouse(h,478,420 if theme=='default' else 384+dy)
        gui.PostMessage(h,0x200,0,748 | (645 << 16))
        time.sleep(.15)
        cover=theme+'-gallery.png'
        capture(h,cover)
        shutil.copyfile(shots/cover,dest/cover)
    if not cover_only:
        gallery_details(lang,theme,home,args)


def gallery_details(lang,theme,home,args):
    dest=root/'build/pages/gallery'/lang
    dest.mkdir(parents=True,exist_ok=True)
    modern=theme=='default'
    with opened(home,'overview.xml',*args,'--preview-tip') as h:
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
        time.sleep(1.1)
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
    layered_corners()
    with tempfile.TemporaryDirectory(dir=root/'build') as tmp:
        home=Path(tmp)/"bin"
        shutil.copytree(root/"bin",home,ignore=shutil.ignore_patterns("log","*.html","*.pdb"))
        for language in ('en_US','zh_CN'):
            for skin in ('win98','winxp','default'):
                gallery(language,skin,home)
