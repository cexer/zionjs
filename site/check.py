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
for file,lang in [("README.md",""),("README.zh-CN.md","zh/")]:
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
    if p.parent==pages and (root/'bin/zionjs/components'/(p.stem+'.zut')).exists():
        parts=re.findall(r'<button>Copy</button><span>(.*?)</span>',text,re.S)
        snippet=html.unescape(parts[0])
        if not snippet.startswith('<zui-window'):
            snippet='<zui-window>'+snippet+'</zui-window>'
        assert dll.zionjsParseTemplate(snippet.encode()),(p,dll.zionjsGetLastError())
        if len(parts)>2:
            subprocess.run(["node","--check"],input=html.unescape(parts[1]).encode(),check=True)
        examples+=1
assert examples==34
print(len(files),"pages linked;", examples,"component examples compiled")
