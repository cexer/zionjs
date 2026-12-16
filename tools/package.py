"""Build and verify the complete x64 SDK, including the C test host and its samples."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
dist.mkdir(exist_ok=True)
output = dist / "ZionJS-x64.zip"
dlls = ("zionjs.dll", "lua51.dll", "wke.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll")
files = [root/"bin"/name for name in dlls]
files.extend(root/name for name in ("README.md", "lib/zionjs.lib", "lib/lua51.lib", "lib/wke.lib",
                                    "3rdparty/LuaJIT/COPYRIGHT", "bin/tests.exe"))
# Keep release inputs explicit. Never walk bin/log or include a local HTML cache.
folders = {
    "bin/zionjs": {".css", ".js", ".lua", ".zut", ".txt"},
    "bin/tests": {".css", ".js", ".xml"},
    "tests": {".py", ".c", ".h"},
    "docs": {".md", ".txt"},
    "include": {".h", ".hpp"},
}
for directory, extensions in folders.items():
    files.extend(p for p in (root/directory).rglob("*") if p.is_file() and p.suffix in extensions)

with tempfile.TemporaryDirectory(dir=dist) as tmp:
    candidate = Path(tmp)/output.name
    with zipfile.ZipFile(candidate, "w", zipfile.ZIP_DEFLATED) as z:
        for p in sorted(files):
            z.write(p,p.relative_to(root))
    with zipfile.ZipFile(candidate) as z:
        if z.testzip() is not None:
            raise ValueError("Archive failed integrity check")
        location = Path(tmp)/"extracted"
        z.extractall(location)
    home = location/"bin"
    if {f.name for f in home.iterdir()} != set(dlls) | {"zionjs","tests","tests.exe"}:
        raise ValueError("Unexpected bin files")
    # Use the test script inside the archive so missing files cannot hide behind the checkout.
    subprocess.run([sys.executable,"-B","tests/smoke.py"],cwd=location,check=True,timeout=60)
    candidate.replace(output)
print(output,output.stat().st_size,hashlib.sha256(output.read_bytes()).hexdigest())
