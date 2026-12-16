"""Build runtime and C SDK archives. Neither includes the test host or its data."""
from pathlib import Path
import hashlib
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
dist.mkdir(exist_ok=True)
dlls = ("zionjs.dll", "lua51.dll", "wke.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll")
runtime = [root / "bin" / name for name in dlls]
runtime.extend(p for p in (root/"bin/zionjs").rglob("*") if p.is_file()
               and p.suffix in (".css", ".js", ".lua", ".zut", ".txt"))
sdk = [root / name for name in ("README.md", "lib/zionjs.lib", "lib/lua51.lib", "lib/wke.lib",
                                 "3rdparty/LuaJIT/COPYRIGHT")]
for name in ("docs", "include"):
    sdk.extend(p for p in (root/name).rglob("*") if p.is_file())


def package(name, files, base):
    output = dist/name
    with tempfile.TemporaryDirectory(dir=dist) as tmp:
        candidate = Path(tmp)/name
        with zipfile.ZipFile(candidate, "w", zipfile.ZIP_DEFLATED) as z:
            for p in sorted(files):
                if "tests" in p.relative_to(root).parts or p.suffix in (".exe",".html",".pdb"):
                    raise ValueError(p)
                z.write(p,p.relative_to(base))
        with zipfile.ZipFile(candidate) as z:
            if z.testzip() is not None:
                raise ValueError("Archive failed integrity check")
            location = Path(tmp)/"extracted"
            z.extractall(location)
        home = location if base==root/"bin" else location/"bin"
        if {f.name for f in home.iterdir()} != set(dlls) | {"zionjs"}:
            raise ValueError("Unexpected runtime files")
        subprocess.run([sys.executable,"-B",str(root/"tests/smoke.py"),"--runtime",str(home)],
                       cwd=tmp,check=True,timeout=20)
        candidate.replace(output)
    print(output, output.stat().st_size, hashlib.sha256(output.read_bytes()).hexdigest())


package("ZionJS-runtime-x64.zip", runtime, root/"bin")
package("ZionJS-x64.zip", runtime+sdk, root)
