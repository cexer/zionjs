---
name: zionjs-website
description: Maintain the English and Chinese ZionJS READMEs, GitHub Pages guides, API and component references, WKE screenshots and live example checks. Use for documentation generation and authorized publication.
---

# Maintain the README and website

## Locate the source

- Use [README.md](../../../README.md) as the English entry and [README.zh_CN.md](../../../README.zh_CN.md) as its Chinese companion. Keep reciprocal links. The site generator extracts the introductory material up to the component index. If a heading changes, check the extraction logic in [site/build.py](../../../site/build.py).
- Present the purpose, inputs and rendered output first. Then give one minimal runnable example with expected results. Explain one rule per section, then combinations and edge cases. Keep themes and localization separate. Cover Win98 as the default, XP and modern styles where relevant. Use the project's public WKE link `https://github.com/cexer/wke`.
- Edit `site/en/` and `site/zh/` together. For shared content use `site/components.txt`, `controls.txt`, `parameters.txt`, `events.txt`, `options.txt`, `javascript.txt` and `c_api.txt`. Check `site/js_reference.py`, `site/c_api.py` and `site/build.py` for lookup keys, page groups and generated signatures. Preserve existing page slugs and cross-links. Component pages include source from the actual ZUT, scripts and explicitly linked CSS. Confirm links resolve to current component subdirectories.
- Match the [template skill](../zionjs-template/SKILL.md). Show declaration, generated markup, interactions and the API that owns each behavior. Use jQuery for UI examples. Explain instance access, shared methods, arguments, defaults, events, returns and failures. Link complete examples rather than presenting fragments as runnable files. Use safe synthetic data.

## Theme updates

- Update both theme tutorials, window option tables and README examples together. The identifier is `modern` and omitting the theme selects `win98`. Keep screenshot prefixes consistent with site/gallery.py and tests/gallary.py.
- Show the CSS declaration and file side by side. Explain component source paths, cascade order, lazy pages, hot switches and unavailable overrides. Read the [component style rules](../zionjs-template/references/style.md).
- Exercise the tutorial in a disposable SDK. Verify computed colors and that switching away removes the override without recreating controls. Review Markdown links and copied examples as well as the generated website.

## Prepare the website checkout

Check `git -C build/pages rev-parse --show-toplevel` and `git -C build/pages status -sb` before writing. Verify the top level is exactly build/pages and the branch is gh-pages. Git can otherwise report the parent repository. A fresh checkout needs the existing gallery assets. When the destination is absent and origin has been verified, create it before generating HTML.

```powershell
git worktree add --track -b gh-pages build/pages origin/gh-pages
```

If a local gh-pages branch exists, inspect `git worktree list` and reuse its existing checkout or use `git worktree add build/pages gh-pages` when free. Preserve unrelated files and existing clones. Never clear the output directory to resolve a checkout conflict.

## Generate and validate

With Python 3, Node.js and matching Release binaries available, run from the source root.

```powershell
python -B site/build.py
if ($LASTEXITCODE -ne 0) { throw 'Site generation failed' }
python -B site/check.py
if ($LASTEXITCODE -ne 0) { throw 'Manual validation failed' }
python -B site/check_examples.py
if ($LASTEXITCODE -ne 0) { throw 'WKE examples failed' }
```

- The generator reads the SDK version from src/version.h. Review the generated English root and zh/ mirror. Run link, image, copy block, API inventory and template checks. New pages or changed example ordering may require corresponding changes to validation. Update the behavioral assertions rather than bypassing them.
- Check the actual rendered examples with the Release DLL. Use a headless browser for navigation, language links, copy buttons, search and theme previews for relevant changes. Apply the [background testing rules](../zionjs-test/SKILL.md) to captures and preview tools. Run `tests/gallary.py` only in an isolated session or with specific permission. Browser rendering of the site and WKE rendering of the application are separate checks.
- Use `site/gallery.py` for viewports and [the test skill](../zionjs-test/SKILL.md) for verified WKE captures. Keep curated bilingual examples for all supported themes. Exclude unrelated desktop content and secrets. Review the generated diff for stale pages because regeneration may leave removed HTML behind.

## Publish when requested

Follow the [repo skill](../zionjs-repo/SKILL.md) for privacy and change scope. Commit sources on master and reviewed generated files in the website checkout separately. Verify the website remote, push gh-pages, confirm its remote SHA, then check the Pages deployment for that exact SHA. Fetch changed English and Chinese pages from `https://cexer.github.io/zionjs/` and compare with generated files, accounting for line endings and CDN delay. Report deployment or verification failures as such.
