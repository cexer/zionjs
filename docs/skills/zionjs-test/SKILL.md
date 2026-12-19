---
name: zionjs-test
description: Run ZionJS Release samples and regression checks, reproduce template, lifecycle, WKE, drag-and-drop or painting failures, and verify an extracted SDK or an interactive UI change.
---

# Test ZionJS on Windows

Run in the repository root with x64 Python 3, assertions enabled and current [Release artifacts](../zionjs-build/SKILL.md). Start with the smallest failing case, then exercise the broader regression that covers the affected layer.

## Keep tests off the foreground

1. Check the complete launch path, including subprocesses, before running a test. Keep the user's current window, keyboard focus, pointer, clipboard and desktop unchanged. Do not activate, raise, maximize, minimize or restore windows on their desktop. Do not send system-wide input or capture the desktop.
2. Start with source checks, then use a hidden host or an offscreen WKE view. For a hidden ZionJS example, follow [check_examples.py](../../../site/check_examples.py). Create the window, get the WebView, pump a bounded loop with `zionjsRunLoop` and `zionjsQuitLoop`, inspect the DOM and destroy the window. Omit `zionjsShowWindow` and `zionjsRunWindow`. Review page scripts for calls that show or activate windows. Target only the test view.
3. When a real foreground window is necessary, use an available dedicated test session that does not share the user's input or display. Never switch the user's desktop. A copied executable, hidden launcher, minimized window or subsequent focus restoration does not isolate a GUI test. Honor in-place testing requests.
4. If isolation is unavailable, continue safe checks and report what remains untested. Ask before any foreground test on the user's desktop, explaining which interaction needs focus. Stop if another application or the user takes focus. Do not reclaim it or retry pointer movement. A general request to test, package or publish does not authorize foreground interaction.

## Background checks

From the repository root, choose checks that cover the change. For example, run `git diff --check` and `node --check bin/zionjs/ui.js` for framework edits. For documentation, use the [website workflow](../zionjs-website/SKILL.md). Report syntax checks, offscreen rendering and actual desktop interaction separately. Offscreen pixels cannot establish real cursor tracking, focus, tray activation or final desktop composition.

## Interactive checks in an isolated session

The following commands can show windows. Apply the foreground rules above to **all remaining sections**. The test host calls `zionjsRunWindow` even with `--smoke`. The SDK packager also invokes `tests/smoke.py` on its extracted archive.

```powershell
python -B tests/smoke.py
if ($LASTEXITCODE -ne 0) { throw 'ZionJS smoke failed' }
```

[smoke.py](../../../tests/smoke.py) copies bin into a temporary SDK, exercises the real C host and WKE, runs cold and warm samples and invokes native ABI checks. Its Python child imports [zut_syntax.py](../../../tests/zut_syntax.py). Do not assume running the latter file alone executes the suite. Do not disable assertions with Python optimization.

| Change | What to exercise |
| --- | --- |
| ZUT or XML parsing | Add positive and rejected cases to zut_syntax.py. Verify rendered markup, quoting, whitespace, scoped children, declarations in either order, raw bodies and unchanged application XML escaping. |
| Component behavior | Extend `tests/automatic.xml` and the WKE checks in smoke.py. Verify XML-only behavior before adding application code. Check two instances, isolated state, repeat mount, disposal and event counts. |
| Component CSS or theme switching | Run smoke.py, which calls [component_styles.py](../../../tests/component_styles.py). Check resource order, deduplication, absent files, failed switches, state retention and fresh CSS on a cache hit. Compare win98, winxp and modern at two sizes in both languages. |
| Window or bridge | Check real HWND behavior, command results, posted events, two-window lifetime, language updates and graceful shutdown. Preserve callback lifetimes until windows and loops finish. |
| SDK archive | From the source checkout run `python -B tests/smoke.py <extracted-sdk-root>`. Pass the directory containing bin. Never use the source tree as a substitute for an extracted package check. |
| Website snippets | Run the [website checks](../zionjs-website/SKILL.md) including check_examples.py. It exercises published copy blocks with the local Release DLL. |

## Interactive examples in an isolated session

- `.\bin\tests.exe` opens `bin/tests/gallary.xml`. The spelling gallary is intentional. Pass `overview.xml` or `controls.xml` as a file name, not a path prefixed with tests. Use `--lang=zh_CN` and `--lang=en_US` for explicit languages. Try `--multi` for window lifetime work. Use `--smoke` only for samples supporting the verification callback.
- Drop a trusted XML file with a window root onto the running host. Preview loads local scripts and sibling components in memory. Check that preview leaves no generated HTML beside the source. For a focused example use [the skill fixture](../zionjs-template/assets/app.xml).
- Read the new entries for the test PID from `bin/log/tests-YYYY-MM-DD.log`. The file is appended across runs. The relocated smoke copy has its own temporary logs. Cache states are written, hit and memory. Investigate invalidation before clearing anything. Capture the first failure and isolate the input responsible.

## Window and input checks in an isolated session

- `python -B tests/drop.py` needs pywin32 and tests real file drops, adjacent files and repeated previews.
- `python -B tests/desktop.py` needs pywin32 and Pillow. It opens sample windows and writes captures to `build/screens/`. Some pointer checks depend on 96 DPI. Verify the actual window and DPI before interpreting pixel differences.
- `python -B tests/gallary.py` is a 96 DPI publication capture workflow. It writes into `build/pages/gallery/`. Use it only when refreshing curated screenshots. Review real pixels, labels and language, and do not publish temporary captures.
- For rendering work, compare `python -B tests/frame_timing.py --loop shared --interval 16` with the same command using `--loop window`. Keep viewport, hardware and interval fixed. Report distinct client frames, JS callbacks, gaps and CPU separately. A paint observation cannot certify a monitor present.

Only interact with windows created by the run. Keep sensitive text and unrelated desktop contents out of captures. Compare Win98, XP and Modern where relevant, both languages, normal and resized windows, menu focus, clipping, hover and disabled states. Distinguish skipped checks from passes. Report binaries tested, commands, observations, regressions and unverified behavior.
