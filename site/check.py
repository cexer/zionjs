"""Validate the generated manual and compile every component example with ZionJS."""
from pathlib import Path
import ctypes as c
import html
import os
import re
import subprocess
root=Path(__file__).resolve().parents[1]
pages=root/'build/pages'
files=list(pages.rglob("*.html"))
assert len(files)==78
for file,lang in [("README.md",""),("README.zh_CN.md","zh/")]:
    readme=(root/file).read_text("utf8")
    assert "(https://cexer.github.io/zionjs/"+lang+")" in readme.splitlines()[2]
    for link in re.findall(r"\]\(([^)]+)\)",readme):
        if link.startswith("https://cexer.github.io/zionjs/"):
            assert (pages/link.split("/zionjs/",1)[1]).exists(), link
        elif not link.startswith("https://"):
            assert (root/link).exists(), link
examples=0
with os.add_dll_directory(str(root/'bin')):
    dll=c.CDLL(str(root/'bin/zionjs.dll'))
dll.zionjsParseTemplate.restype=dll.zionjsGetLastError.restype=c.c_char_p
for p in files:
    text=p.read_text(encoding="utf8")
    assert text.count('aria-current="page"')==1
    for link in re.findall(r'href="(.*?)"',text):
        if not link.startswith("https://"):
            assert (p.parent/link).is_file(),(p,link)
    if (root/'bin/zionjs/components'/(p.stem+'.zut')).exists() or p.stem=="index":
        images=re.findall(r'<img [^>]*src="([^"]+)"',text)
        lang="en_US" if p.parent==pages else "zh_CN"
        assert len(images)==3 and all((p.parent/src).is_file() and "/"+lang+"/" in src for src in images),p
        assert "win98-" in images[0] and "winxp-" in images[1] and "default-" in images[2]
        if p.stem=="index":
            assert all(x.endswith("-gallery.png") for x in images)
            continue
        parts=re.findall(r'<button>[^<]+</button><span>(.*?)</span>',text,re.S)
        assert len(parts)>=2,p
        for part in parts[:-1]:
            snippet=html.unescape(part)
            if snippet.startswith("ZionJS.ready"):
                subprocess.run(["node","--check"],input=snippet.encode(),check=True)
            else:
                if not snippet.startswith('<zui-window'):
                    snippet='<zui-window>'+snippet+'</zui-window>'
                assert dll.zionjsParseTemplate(snippet.encode()),(p,dll.zionjsGetLastError())
        examples+=1
assert examples==68
print(len(files),"pages linked;",examples,"bilingual component pages checked")
