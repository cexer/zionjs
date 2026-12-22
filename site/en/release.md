## Overview: build, verify, package, ship

ZionJS has two deliverables: the native runtime (`zionjs.dll` and its runtime DLLs/resources) and the static manual in `build/pages` (the `gh-pages` worktree). The sequence is always:

1. **Build** the x64 Release DLL and tests (`build.bat r` or Visual Studio solution).
2. **Verify** static template/API checks and the real WKE smoke/regression suites.
3. **Package** a versioned SDK ZIP and verify a relocated extraction.
4. **Publish** only when explicitly requested (website worktree and/or release assets).

## Build

Use Windows x64, Visual Studio 2022 with Desktop development with C++, and Python 3; zmake must be on `PATH`. Run from the checkout root:

```bat
build.bat r
```

`build.bat r` regenerates project files with zmake and builds `dll-release | x64`. `zionjs-vs2022.sln` also builds directly when project files are current. The output lands in `bin/` (`zionjs.dll`, `wke.dll`, LuaJIT, runtime DLLs, `tests.exe` and `bin/zionjs/` resource tree). The compiler version in the header is `ZIONJS_FILE_VERSION_STRING`; the manual header reads `src/version.h` automatically. ABI 1.0 (`ZIONJS_ABI_VERSION`) is independent from the file version.

## Test and verify

```bat
python -B tests/smoke.py
python -B site/check.py
python -B site/check_examples.py
python -B tools/package.py
```

What each check proves:

- `tests/smoke.py`: native window creation, bridge, locale and log behavior on a real WKE view.
- `site/build.py` + `site/check.py`: bilingual manual generation, links, anchors, component inventory, tutorial/API integrity.
- `site/check_examples.py`: every copy block in the manual compiles/runs against the local DLL and WKE; the theme guide round-trips ink → modern → ink.
- `tools/package.py`: versioned SDK ZIP layout and relocated SDK verification.

**Desktop isolation:** smoke tests and SDK packaging launch desktop windows, even with `--smoke`. For unattended work use a dedicated test session away from the active desktop; do not move the user's pointer or steal focus. If a test must use the current desktop, get explicit permission for that run and report any unverified interaction separately. Static checks (`site/check.py`) can run without showing windows.

## Package and deploy an application

Packaging increments the DLL file version and verifies a relocated extraction. The SDK includes `include/`, `lib/`, `bin/tests.exe`, demo resources, [zdevtools](zdevtools.html) and its offline guide. The standalone inspector uses `bin/zdevtools.exe`. In-process inspection needs only the DLL and the complete `bin/zionjs/` tree, including `devtools.js` and `devtools/`. To ship your own product, place beside your EXE:

- the six runtime DLLs from the SDK `bin/` (including `zionjs.dll` and WKE/LuaJIT dependencies),
- the complete `bin/zionjs/` resource tree (templates, component scripts/CSS, themes, jQuery, `ui.js`, compiler),
- your `app/` directory containing `app.xml`, application JavaScript and `components/`,
- license notices (ZionJS 0BSD, WKE notices, third-party terms).

Keep generated HTML cache files, logs and personal settings out of the package. Entry paths in `entry` are resolved relative to `zionjs.dll`; with `preview = 1`, `entry` is a trusted absolute local XML path and no disk cache is written.

## Website publishing

The manual generator writes to `build/pages`, which is a separate `gh-pages` worktree. Set it up once if missing:

```bat
git worktree add --track -b gh-pages build/pages origin/gh-pages
```

Generate and validate from the source root:

```bat
python -B site/build.py
python -B site/check.py
python -B site/check_examples.py
```

Review the English root and `zh/` mirror. Commit source changes on `master` and generated files in the `gh-pages` worktree separately; only publish when requested, verify the remote SHA, and check the deployed pages for that SHA. Browser verification of navigation, language links, copy buttons, search and theme previews is separate from WKE rendering verification.

## Troubleshooting

- **No window / load failure:** check `entry` is relative to `zionjs.dll` (or an absolute path with `preview = 1`), and that every DLL and `bin/zionjs/` is beside the EXE. A missing dependency can stop Windows before `main`. Read `zionjsGetLastError()` immediately on every failed call.
- **Cache questions:** `zionjsGetCacheState` returns `written`, `hit` or `memory`; `memory` means no on-disk cache was used. Generated HTML is ignored by git; edit XML/ZUT/CSS/JS sources, not the cache.
- **Logging:** install `zionjsSetLogOptions` with a level, callback and opaque context; levels are `DEBUG`, `INFO`, `WARNING`, `ERROR`. The demo appends logs under `bin/log/`. In JS use `ZionJS.log("warning", "Missing value")` or `console.*`; `ZionJS.log` returns the host's acceptance boolean.
- **Themes/layout:** run `site/check_examples.py` or verify in WKE; confirm component style declarations live beside their ZUT and target theme names match `body.<theme>`.
- **Licensing and safety:** load trusted local content only. Check [WKE notices](licenses/wke/NOTICE.txt), third-party licenses and Microsoft runtime terms before redistributing. SwinX is disabled on Windows.
