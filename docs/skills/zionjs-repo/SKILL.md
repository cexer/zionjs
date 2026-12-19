---
name: zionjs-repo
description: Maintain the ZionJS Git checkout and GitHub repository. Review public changes for sensitive content, prepare scoped commits, verify pushes and tags, and publish tested release assets when authorized.
---

# Maintain the ZionJS repository

Confirm which repository, branch and actions the user intends. A local commit, remote push, GitHub Release and Pages deployment have separate effects. Keep changes to dependent applications within the requested scope.

## Establish scope safely

```powershell
git status --short --branch
git branch --show-current
git remote
git diff --stat
git diff --cached --name-status
gh repo view --json nameWithOwner,visibility,defaultBranchRef
```

The public project is `cexer/zionjs`. Source normally uses `master`. The website uses a separate `gh-pages` checkout under `build/pages/`. Confirm the selected repository and upstream before writing. Do not print remote URLs containing credentials. Check whether the CLI can access the intended repository without exposing authentication material.

## Protect private information

1. Start with file names, sizes and change statistics. Check ignored and generated paths that an explicit add or packaging script could include. Keep credentials, local environment files, machine configuration, logs, dumps, personal settings, private URLs and session data out of public artifacts.
2. Scan staged content and all outgoing commits with an available secret scanner in redacted mode. For manual triage, the following command prints only paths. It is a heuristic and misses binary, encoded and unrecognized secrets.

```powershell
git grep --cached -I -i -l -E '(password|api[_-]?key|access[_-]?token|authorization|private key|client[_-]?secret|cookie)' -- .
```

3. Review hits privately by category and inspect text changes after screening. Check screenshots for private titles, names, paths, keys and clipboard content. Inspect archive inventories, embedded config, compiled resources and metadata independently. A clean working tree cannot prove an outgoing history or ZIP is safe.
4. Use OS credential storage and an authenticated CLI. Never capture or send token values, environment dumps, private key material, cookies, authenticated URLs or unredacted diagnostics. Use synthetic examples. If a secret is found, pause the affected publication and identify only its location and category. Remove it from intended changes without discarding user work. An exposed secret needs revocation or rotation. Obtain authorization for credential changes, history rewrites and force pushes.

## Commit and push

- Stage explicit paths. Inspect `git diff --cached --name-status`, `git diff --cached --stat` and `git diff --cached --check`. If unrelated changes were staged beforehand, preserve their index state and commit only intended content. Keep independent tasks in separate commits.
- Track requested Release DLL, test host, SDK dependencies, license files and relevant VS2022 projects. Avoid caches, generated HTML in bin, build logs, reports, personal test data, node_modules and mass screenshot collections. Public example images belong to the curated documentation workflow.
- When pushing is authorized, confirm the remote head and fetch updates. Review the outgoing range with `git log --oneline origin/master..HEAD` after screening. Check divergence with `git rev-list --left-right --count origin/master...HEAD`. Resolve unexpected divergence with the user instead of overwriting it.
- Push the intended ref explicitly. For master, use `git push origin HEAD:refs/heads/master` and compare `git rev-parse HEAD` with `git ls-remote origin refs/heads/master`. Do this separately for each repository in scope. Leave a precise record of any unsent changes.

## Publish a requested release

Follow the [background testing rules](../zionjs-test/SKILL.md) even for release verification. Archive inventory, SHA-256 comparisons and GitHub checks need no visible window.

Use [the build workflow](../zionjs-build/SKILL.md) to prepare and test an archive. Match its version to the fixed DLL resource and the source commit. Verify the tag is unused locally and remotely. Use a versioned tag such as `v<file-version>`. Point it at the verified commit. Follow the requested release-note policy. Never replace an existing tag or asset just to clear an upload error.

After upload, verify the release is public, no longer a draft and marked latest if requested. Check the tag target, asset name, byte count and SHA-256 against the local ZIP. If no remote digest is available, download the asset to a separate temporary location and hash the bytes. Return the actual release or download URL. On timeout check the remote state before retrying. Avoid duplicate releases or partial uploads. Verify [Pages](../zionjs-website/SKILL.md) separately when documentation was changed.
