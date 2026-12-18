---
name: zionjs-test
description: Run ZionJS Release samples and regression checks, reproduce template, lifecycle, WKE, drag-and-drop or painting failures, and verify an extracted SDK or an interactive UI change.
---

# Test ZionJS on Windows

Run in the repository root with x64 Python 3, assertions enabled and current [Release artifacts](../zionjs-build/SKILL.md). Start with the smallest failing case, then exercise the broader regression that covers the affected layer.

## Core checks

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

## Run an interactive example

- `.\bin\tests.exe` opens `bin/tests/gallary.xml`. The spelling gallary is intentional. Pass `overview.xml` or `controls.xml` as a file name, not a path prefixed with tests. Use `--lang=zh_CN` and `--lang=en_US` for explicit languages. Try `--multi` for window lifetime work. Use `--smoke` only for samples supporting the verification callback.
- Drop a trusted XML file with a window root onto the running host. Preview loads local scripts and sibling components in memory. Check that preview leaves no generated HTML beside the source. For a focused example use [the skill fixture](../zionjs-template/assets/app.xml).
- Read the new entries for the test PID from `bin/log/tests-YYYY-MM-DD.log`. The file is appended across runs. The relocated smoke copy has its own temporary logs. Cache states are written, hit and memory. Investigate invalidation before clearing anything. Capture the first failure and isolate the input responsible.

## Targeted checks

- `python -B tests/drop.py` needs pywin32 and tests real file drops, adjacent files and repeated previews.
- `python -B tests/desktop.py` needs pywin32 and Pillow. It opens sample windows and writes captures to `build/screens/`. Some pointer checks depend on 96 DPI. Verify the actual window and DPI before interpreting pixel differences.
- `python -B tests/gallary.py` is a 96 DPI publication capture workflow. It writes into `build/pages/gallery/`. Use it only when refreshing curated screenshots. Review real pixels, labels and language, and do not publish temporary captures.
- For rendering work, compare `python -B tests/frame_timing.py --loop shared --interval 16` with the same command using `--loop window`. Keep viewport, hardware and interval fixed. Report distinct client frames, JS callbacks, gaps and CPU separately. A paint observation cannot certify a monitor present.

For visible tests, avoid interfering with a user's session. Only interact with windows created by the run. Keep sensitive text and unrelated desktop contents out of captures. Compare Win98, XP and Modern where relevant, both languages, normal and resized windows, menu focus, clipping, hover and disabled states. Distinguish skipped checks from passes. Report binaries tested, commands, observations, regressions and unverified behavior.
