"""Assemble a relocatable release SDK and exercise its extracted files."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
output = root/"dist"/"ZionJS-x64.zip"
output.parent.mkdir(exist_ok=True)
files = [root/p for p in ("README.md","examples/demo.c","lib/zionjs.lib","lib/lua51.lib",
                          "3rdparty/LuaJIT/COPYRIGHT","3rdparty/wke.h","tests/smoke.py",
                          "tests/desktop.py","bin/demo.exe","bin/zionjs.dll","bin/lua51.dll",
                          "bin/wke.dll","bin/msvcp140.dll","bin/vcruntime140.dll","bin/vcruntime140_1.dll")]
for name in ("docs","include","bin/zion"):
    files.extend(p for p in (root/name).rglob("*") if p.is_file() and p.suffix not in (".html",".tmp"))
with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
    candidate=Path(tmp)/output.name
    with zipfile.ZipFile(candidate,"w",zipfile.ZIP_DEFLATED) as z:
        for p in sorted(files):
            z.write(p,p.relative_to(root))
    with zipfile.ZipFile(candidate) as z:
        if z.testzip() is not None:
            raise ValueError("Archive failed integrity check")
        z.extractall(tmp)
    subprocess.run([sys.executable,"-B","tests/smoke.py"],cwd=tmp,check=True)
    candidate.replace(output)
print(output, output.stat().st_size, hashlib.sha256(output.read_bytes()).hexdigest())
