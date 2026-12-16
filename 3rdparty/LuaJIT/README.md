LuaJIT v2.1 from https://github.com/LuaJIT/LuaJIT at b82d612fe6d4d9901e63cb9fb9d7ddd201b03180.

source.tar.gz is a source-only git archive of src, dynasm, COPYRIGHT and .relver, with git export substitution. SHA256 cc12c54e36390e9d74d6fbe1d4e177ef81a9561b7f983848fc2b4fb33c2ea47a.
See ../../licences/luajit.LICENSE.txt. tools/zluajit.cmd extracts into build/luajit and calls upstream msvcbuild.bat in dynamic mode with LUAJIT_ENABLE_CHECKHOOK. bin/lua51.dll is shared by the host and framework. lib/lua51.lib is its import library.
