"""Build and verify the complete x64 SDK, including the C test host and its samples."""
from pathlib import Path
import hashlib
import msvcrt
from file_version import build_release, file_version
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
dist = root / "dist"
dist.mkdir(exist_ok=True)
dlls = ("zionjs.dll", "lua51.dll", "wke.dll", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll")
files = [root/"bin"/name for name in dlls]
files.extend(root/name for name in ("README.md", "README.zh_CN.md", "lib/zionjs.lib", "lib/lua51.lib", "lib/wke.lib",
                                    "LICENSE", "bin/tests.exe", "bin/zdevtools.exe", "docs/zdevtools.md"))
licenses = [root/"licenses"/(name+".LICENSE.txt")
            for name in ("jquery", "autolayout", "kiwi", "luajit", "cjson", "pugixml")]
files.extend(licenses)
files.extend(root/"docs/images"/(stem+"-"+lang+".png")
             for stem in ("zdevtools","sources","lua","ztrayit") for lang in ("en_US","zh_CN"))
files.append(root/"bin/zionjs/devtools/inspector.xml")
files.extend(root/"docs"/name for name in ("api.md","architecture.md","dependencies.md"))
files.extend((root/"licenses/wke").glob("*.txt"))
# Keep release inputs explicit. Never walk bin/log or include a local HTML cache.
folders = {
    "bin/zionjs": {".css", ".js", ".lua", ".zut"},
    "bin/tests": {".css", ".js", ".xml", ".zut", ".png", ".ico"},
    "examples/counter": {".cmd", ".js", ".zut", ".xml", ".c"},

    "include": {".h", ".hpp"},
}
for directory, extensions in folders.items():
    files.extend(p for p in (root/directory).rglob("*") if p.is_file() and p.suffix in extensions)

(root/"build").mkdir(exist_ok=True)
with (root/"build/package.lock").open("a+b") as lock:
    lock.seek(0)
    msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1)
    version = build_release(root)
    output = dist / ("ZionJS-"+".".join(map(str,version))+"-x64.zip")
    if output.exists():
        raise FileExistsError(output)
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
        if {f.name for f in home.iterdir()} != set(dlls) | {"zionjs","tests","tests.exe","zdevtools.exe"}:
            raise ValueError("Unexpected bin files")
        for relative in ("zdevtools.exe", "zionjs/devtools/inspector.xml",
                         "zionjs/devtools/inspector.js", "zionjs/devtools/components/devsources/devsources.js", "zionjs/devtools.js"):
            if not (home/relative).is_file() or not (home/relative).stat().st_size:
                raise ValueError("Missing inspector asset: "+relative)
        for definition in (root/"bin/zionjs/devtools/components").glob("*/*.zut"):
            for asset in definition.parent.iterdir():
                if asset.suffix in (".zut", ".js", ".css") and not (location/asset.relative_to(root)).is_file():
                    raise ValueError("Missing DevTools component asset: "+asset.name)
        if (location/"tests").exists() or any(location.rglob("*.py")):
            raise ValueError("Test sources or automation scripts in SDK")
        # Run the repository harness against the extracted binaries and resources.
        subprocess.run([sys.executable,"-B",str(root/"tests/smoke.py"),str(location)],
                       cwd=location,check=True,timeout=60)
        if file_version(home/"zionjs.dll")!=version:
            raise RuntimeError("Packaged DLL changed during packaging")
        candidate.rename(output)  # Windows refuses to replace a previous release
    print(output,output.stat().st_size,hashlib.sha256(output.read_bytes()).hexdigest())
