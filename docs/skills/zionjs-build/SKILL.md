---
name: zionjs-build
description: Build or troubleshoot ZionJS on Windows x64, change native interfaces or zmake inputs, verify DLL and C host outputs, or assemble a versioned SDK when requested.
---

# Build ZionJS

Run from the checkout root in PowerShell. Use [zmake.lua](../../../zmake.lua) and [build.bat](../../../build.bat) as the build contract. Changes to templates, JS and CSS normally need fresh resources and a new window. A C++ parser change also needs a matching DLL.

## Release build

Use Windows x64, Visual Studio 2022 with Desktop development with C++ and a Windows SDK. The build uses vswhere to locate MSBuild. Put the zmake bin directory on PATH. Check the shell can find the actual batch file.

```powershell
Get-Command zmake.bat
Get-Process -Name tests -ErrorAction SilentlyContinue
.\build.bat r
if ($LASTEXITCODE -ne 0) { throw 'ZionJS Release build failed' }
Get-Item bin/zionjs.dll, bin/tests.exe, lib/zionjs.lib |
    Select-Object FullName, Length, LastWriteTime
(Get-Item bin/zionjs.dll).VersionInfo.FileVersionRaw.ToString()
Get-FileHash -Algorithm SHA256 bin/zionjs.dll, bin/tests.exe
```

- The script regenerates `zionjs-vs2022.sln` and the tracked project files in `build/`, selects `dll-release|x64` and builds the C++17 library and C test host. Edit generation inputs first. Review generated paths for local machine details. Explicit debug work uses `.\build.bat d` and suffixed outputs. Verify behavior with Release by default.
- A clean checkout includes WKE and LuaJIT header, import library and runtime files. If LuaJIT inputs are missing, [tools/zluajit.cmd](../../../tools/zluajit.cmd) builds from the bundled archive with hook support. Inspect `build/luajit/build.log` on failure. Preserve the shared LuaJIT DLL so a host can use the same runtime.
- Diagnose the first compiler or linker error. For a locked binary, identify the process and path. Close only processes owned by the task. Use a disposable checkout for a build check that should not replace tracked binaries. Include the intended source changes in that checkout and verify their contents.
- A successful incremental build can reuse existing outputs. Check the artifact path and version, and run the [test workflow](../zionjs-test/SKILL.md). Do not commit unrelated binary churn after a documentation-only task.

## Check the host contract

- Use [include/zionjs.h](../../../include/zionjs.h) for sizes, ownership, exports, calling convention and callback parameters. Check the native implementation, C host, tests and API reference together. Initialize the options size and pass opaque unchanged. Keep ABI 1.0 unless an ABI change is requested.
- Verify `bin/` contains the executable and runtime DLLs at the same level. Framework resources live under `bin/zionjs/` and sample assets under `bin/tests/`. The executable loads WKE, LuaJIT and the companion runtime DLLs specified by [tools/package.py](../../../tools/package.py). Inspect [architecture](../../architecture.md) when tracing template compilation, hosting or lifecycle.
- For a dependent application explicitly in scope, compare the complete resource tree, DLL and relevant SDK files against its pinned copy. Check deleted and renamed files as well as additions. Include nested component CSS, scripts, ZUT files and the layout solver. A list of theme files alone does not cover component overrides. Do not silently change a sibling repository.

## Only for an SDK packaging request

The packager launches interactive smoke tests. Apply the [background testing rules](../zionjs-test/SKILL.md) before starting it. If no isolated session is available, verify the build and inputs without reserving a package version. Do not skip the archive tests or claim a verified package.

In an isolated session, run `python -B tools/package.py` once and check its exit code. It takes a lock, reserves a new version in `src/version.h`, rebuilds Release and tests the extracted archive. Even a resource-only SDK update advances the DLL version. A failed attempt may have reserved a number. Inspect the log, header, file version and existing archives before retrying. Never use packaging just to check compilation.

Expect `dist/ZionJS-<DLL file version>-x64.zip`. Check the archive includes bin/tests.exe, demo assets, complete runtime, headers, import libraries, examples, primary license and third-party notices. Exclude test automation, logs, caches and user data. Compare DLL bytes with the tested build. Record the archive SHA-256. Follow the [repository skill](../zionjs-repo/SKILL.md) only for authorized publication.
