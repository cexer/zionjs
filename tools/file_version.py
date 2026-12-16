"""Release numbering is independent from the public C ABI."""
import ctypes as c
from pathlib import Path
import re
import subprocess
import tempfile

def file_version(dll):
    """Read the fixed PE resource without loading or executing the DLL."""
    api = c.WinDLL("version",use_last_error=True)
    path = str(dll.resolve())
    size = api.GetFileVersionInfoSizeW(path,None)
    if not size:
        raise OSError("No file version on "+path)
    data = c.create_string_buffer(size)
    block = c.POINTER(c.c_uint32)()
    length = c.c_uint()
    if not api.GetFileVersionInfoW(path,0,size,data) or not api.VerQueryValueW(
            data,"\\",c.byref(block),c.byref(length)):
        raise c.WinError(c.get_last_error())
    if length.value < 52 or block[0]!=0xFEEF04BD or block[2:4]!=block[4:6]:
        raise ValueError("Invalid or inconsistent file/product version on "+path)
    return (block[2]>>16,block[2]&65535,block[3]>>16,block[3]&65535)

def build_release(root):
    header = root/"src/version.h"
    dll = root/"bin/zionjs.dll"
    text = header.read_text(encoding="ascii")
    match = re.search(r'^#define ZIONJS_FILE_VERSION (\d+,\d+,\d+,\d+)$',text,re.M)
    if not match:
        raise ValueError("Missing version in src/version.h")
    known = [tuple(map(int,match[1].split(",")))]
    if dll.is_file():
        known.append(file_version(dll))
    for archive in (root/"dist").glob("ZionJS-*-x64.zip"):
        version = re.fullmatch(r"ZionJS-(\d+\.\d+\.\d+\.\d+)-x64\.zip",archive.name)
        if version:
            known.append(tuple(map(int,version[1].split("."))))
    parts = list(max(known))
    if max(parts)>65535:
        raise ValueError("Invalid Windows file version")
    for i in reversed(range(4)):
        if parts[i]<65535:
            parts[i]+=1
            break
        parts[i]=0
    else:
        raise OverflowError("No file versions left")
    # Persist the reservation before the build. Failed builds may leave gaps.
    lines = ("// Package version only. ZIONJS_ABI_VERSION is independent.\n"
             "#define ZIONJS_FILE_VERSION "+",".join(map(str,parts))+"\n"
             '#define ZIONJS_FILE_VERSION_STRING "'+".".join(map(str,parts))+'"\n')
    with tempfile.NamedTemporaryFile(dir=header.parent,delete=False) as f:
        f.write(lines.replace("\n","\r\n").encode("ascii"))
    Path(f.name).replace(header)
    subprocess.run([str(root/"build.bat"),"r"],cwd=root,check=True)
    actual = file_version(dll)
    if actual!=tuple(parts):
        raise RuntimeError(f"DLL version {actual} does not match reserved version {parts}")
    return actual
