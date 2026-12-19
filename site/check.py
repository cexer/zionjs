"""Validate the generated manual and compile every component example with ZionJS."""
from pathlib import Path
import ctypes as c
import html
import os
import re
import subprocess
import tempfile
root=Path(__file__).resolve().parents[1]
pages=root/'build/pages'
files=list(pages.rglob("*.html"))
assert len(files)==94
for file,lang in [("README.md",""),("README.zh_CN.md","zh/")]:
    readme=(root/file).read_text("utf8")
    assert "(https://cexer.github.io/zionjs/"+lang+")" in readme.splitlines()[2]
    for link in re.findall(r"\]\(([^)]+)\)",readme):
        if link.startswith("https://cexer.github.io/zionjs/"):
            assert (pages/link.split("/zionjs/",1)[1]).exists(), link
        elif not link.startswith("https://"):
            assert (root/link).exists(), link
def check_tutorial(doc, lang):
    # Validate the actual text behind each Copy button in teaching order.
    blocks = [html.unescape(x) for x in re.findall(r'<button>[^<]+</button><span>(.*?)</span>', doc, re.S)]
    assert len(blocks) == 15, (lang, len(blocks))
    with tempfile.TemporaryDirectory(dir=root/"bin") as test:
        folder = Path(test)
        components = folder/"components"
        components.mkdir()
        xml = folder/"app.xml"

        def render(markup, definition=None):
            if definition is not None:
                (components/"notice.zut").write_text(definition, "utf8")
            xml.write_text(markup, "utf8")
            result = dll.zionjsParseTemplateFile((folder.name+"/app.xml").encode())
            assert result, (lang, dll.zionjsGetLastError())
            return result.decode()

        (components/"counter.zut").write_text(blocks[0], "utf8")
        assert '<button type="button" id="add" height="32">+1</button>' in render(
            '<window><counter id="add" height="32">+1</counter></window>')
        assert blocks[3] in render(blocks[2], blocks[1])
        assert blocks[3] in render(blocks[5], blocks[4])

        def fragment(index, instance):
            wrapper = '<?xml version="1.0" encoding="UTF-8"?><zui><template name="notice">'+blocks[index]+'</template></zui>'
            return render('<window>'+instance+'</window>', wrapper)

        assert '<strong title="Local">OK</strong>' in fragment(6, '<notice message="OK" hint="Local"/>')
        assert '<strong>OK</strong>' in fragment(6, '<notice message="OK"/>')
        assert '<strong' not in fragment(7, '<notice/>')
        assert '<strong>OK</strong>' in fragment(7, '<notice message="OK"/>')
        assert '<strong id="state">OK</strong>' in fragment(8, '<notice message="OK" id="state"/>')
        assert ('正在保存…' if lang=='zh' else 'Saving…') in fragment(9, '<notice/>')
        mixed = 'File <strong>Atlas</strong> saved.'
        assert '<div>'+mixed+'</div>' in fragment(10, '<notice>'+mixed+'</notice>')
        loop = fragment(11, '<notice count="2" message="OK"/>')
        assert '<div>1. OK</div>' in loop and '<div>2. OK</div>' in loop
        assert '<option class="zui-dropitem" value="png">PNG</option>' in render(blocks[12])
        (components/"select.zut").write_text(blocks[13], "utf8")
        out = render('<window><select id="a"/><html:select id="b"/></window>')
        assert '<section><select id="a"></select></section>' in out
        assert '<select id="b"></select>' in out and out.count('<section>') == 1
        assert blocks[14].strip()==(root/'bin/zionjs/components/messagebox/messagebox.zut').read_text('utf8').strip()
    print(lang, len(blocks), 'tutorial blocks verified')


component_pages={line.split('|')[0] for line in (root/'site/components.txt').read_text('utf8').splitlines()}
examples=0
with os.add_dll_directory(str(root/'bin')):
    dll=c.CDLL(str(root/'bin/zionjs.dll'))
dll.zionjsParseTemplate.restype=dll.zionjsGetLastError.restype=c.c_char_p
dll.zionjsParseTemplateFile.restype=c.c_char_p
for p in files:
    text=p.read_text(encoding="utf8")
    assert "document.getElementById(" not in text, p
    assert all(old not in text for old in ("themes/default.css", "theme=&quot;default&quot;",
                                           "win98, winxp, default", "win98、winxp、default")), p
    for target in re.findall(r'href="https://github.com/cexer/zionjs/blob/master/([^"]+)"', text):
        assert (root/target.split("#")[0]).exists(), (p,target)
    assert not re.search(r"\b(?:window\.onTop|ZUI\.(?:rows|messageBox|tabStrip|options|closeMenu|[hv]splitter(?!\.)))\b",text),p
    for asset in re.findall(r'<script src="([^"]+)"',text):
        assert (p.parent/asset).is_file(), (p,asset)
    if p.stem=="javascript":
        api_ids=re.findall(r'<article id="([^"]+)">',text)
        groups={"ZionJS":"ready call log on","window":"sync icon resize move show hide ontop",
                "ZUI":"install notify on emit templates clone component update unmount mount layout pixels theme translate resolve tie",
                "ZI18N":"get text table init has apply","tabs":"has prepare select translate",
                "box":"show dismiss","jquery":"tie translate",
                "ZUI.hsplitter":"dragOwner","ZUI.vsplitter":"dragOwner","ZUI.messagebox":"active",
                "ZUI.tooltip":"dragging","ZUI.tabstrip":"page","ZUI.collection":"attach",
                "ZUI.gridbox":"dragOwner cancelDrag","ZUI.autolayout":"solve builds passes totalMs",
                "gridbox":"rows fit widths","listbox":"rows","menubox":"close","tabstrip":"bind",
                "dropbox":"options","slider":"value","checkbox":"checked","pushbutton":"click",
                "hsplitter":"bind value","vsplitter":"bind value"}
        expected={k+"."+f for k,names in groups.items() for f in names.split()} | {"ZT","$messagebox"}
        assert len(api_ids)==len(expected) and set(api_ids)==expected, (p,expected.symmetric_difference(api_ids))
        snippets=re.findall(r'<button>[^<]+</button><span>(.*?)</span>',text,re.S)
        assert len(snippets)==len(api_ids)
        subprocess.run(["node","--check"],input=html.unescape("\n".join(snippets)).encode(),check=True)
        print(p.parent.name,len(api_ids),'JS entries verified')
    if p.stem=="api":
        from c_api import signatures
        entries=re.findall(r'<article id="(zionjs\w+)">',text)
        assert len(entries)==len(signatures)==24 and set(entries)==set(signatures)
        assert all(getattr(dll, name) for name in entries)
    if p.stem in ("templates","root","attributes"):
        lesson=re.search(r'<section class="lesson">(.*?)</section>',text,re.S)
        assert lesson,p
        samples=[html.unescape(x) for x in re.findall(r'<button>[^<]+</button><span>(.*?)</span>',lesson[1],re.S)]
        if p.stem=="attributes":
            result=dll.zionjsParseTemplate(("<window>"+samples[0]+"</window>").encode())
            assert result and samples[1] in result.decode(),p
        if p.stem=="root":
            for item in (samples[0],*samples[2:5]):
                assert dll.zionjsParseTemplate(("<window><listbox><menubox>"+item+"</menubox></listbox></window>").encode()),p
    if p.stem=="templates":
        check_tutorial(text.replace(lesson[0],""),"zh" if p.parent!=pages else "en")
    assert text.count('aria-current="page"')==1
    for link in re.findall(r'href="(.*?)"',text):
        if not link.startswith("https://"):
            path,_,anchor=link.partition("#")
            dest=p.parent/path if path else p
            assert dest.is_file(),(p,link)
            if anchor: assert f'id="{anchor}"' in dest.read_text('utf8'), (p,link)
    if p.stem == "index":
        images=re.findall(r'<img [^>]*src="([^"]+)"',text)
        lang="en_US" if p.parent==pages else "zh_CN"
        assert len(images)==1 and images[0].endswith("/"+lang+"/counter.png"), p
        assert (p.parent/images[0]).is_file(), p
    if p.stem in component_pages or p.stem == "themes":
        images=re.findall(r'<img [^>]*src="([^"]+)"',text)
        lang="en_US" if p.parent==pages else "zh_CN"
        assert len(images)==3 and all((p.parent/src).is_file() and "/"+lang+"/" in src for src in images),p
        assert "win98-" in images[0] and "winxp-" in images[1] and "modern-" in images[2]
        if p.stem == "themes":
            assert all(x.endswith("-gallery.png") for x in images)
            continue
        template=re.search(r'<summary>([a-z-]+\.zut)</summary>',text)[1]
        assert len(list((root/"bin/zionjs/components").rglob(template)))==1,template
        assert 'id="parameters"' in text and 'id="events"' in text and '<table>' in text,p
        examples_html=text.partition('<h2 id="template">')[0]
        if p.stem in ("root","attributes"):
            examples_html=examples_html.replace(lesson[0],"")
        parts=re.findall(r'<button>[^<]+</button><span>(.*?)</span>',examples_html,re.S)
        assert parts,p
        for part in parts:
            snippet=html.unescape(part)
            if snippet.startswith("ZionJS.ready"):
                subprocess.run(["node","--check"],input=snippet.encode(),check=True)
            else:
                if not snippet.startswith('<window'):
                    snippet='<window>'+snippet+'</window>'
                assert dll.zionjsParseTemplate(snippet.encode()),(p,dll.zionjsGetLastError())
        examples+=1
assert examples==72
print(len(files),"pages linked;",examples,"bilingual component pages checked")
