## Build and test

Use Windows x64 with Visual Studio 2022 Desktop development with C++, zmake on PATH and Python 3. Run from the checkout root.

```bat
build.bat r
python -B tests/smoke.py
python -B tools/package.py
```

Packaging increments the DLL file version and checks a relocated SDK. ABI 1.0 is independent. The SDK contains include, lib, bin/tests.exe and the demo resources. For a product ship your EXE next to the six runtime DLLs, the zionjs resource tree, your app folder and license notices. Keep generated HTML, logs and personal settings out of the package.

## Troubleshooting

- Check entry relative to zionjs.dll. A missing dependency can stop Windows before main.
- Inspect zionjsGetCacheState for written, hit or memory. The last value means no on-disk cache was used for the rendered result.
- Install zionjsSetLogOptions with a level, callback and opaque. Use ZionJS.log("warning", "Missing value") in JS. Levels are DEBUG, INFO, WARNING and ERROR. The demo appends logs under bin/log.
- Use trusted local content only. Check [WKE notices](licenses/wke/NOTICE.txt) and Microsoft runtime terms before redistributing. SwinX is disabled on Windows.
