# Working in ZionJS

ZionJS turns trusted local XML and LuaJIT templates into a Windows x64 desktop UI rendered by WKE. The native implementation lives in `src/`. The C contract is [include/zionjs.h](include/zionjs.h). The host loads files from `bin/zionjs/`. Test automation and the C test host live in `tests/`, runnable samples in `bin/tests/`.

## Repository skills

Read the linked SKILL.md when the task matches. The links work from a checkout without a global skill installation. Combine skills when a change crosses boundaries.

| Skill | When to use it | What it covers |
| --- | --- | --- |
| [zionjs-template](docs/skills/zionjs-template/SKILL.md) | Write XML, ZUT, component logic or a theme. Diagnose rendering or layout. | Naming and formatting, raw template bodies, Lua vs JS evaluation, CSS ownership and theme overrides, WKE behavior and a runnable two-instance example. |
| [zionjs-build](docs/skills/zionjs-build/SKILL.md) | Change native code, exported APIs, dependencies, projects or SDK packaging. | zmake, VS2022 x64 Release, runtime layout, binary verification, ABI and package versions. |
| [zionjs-test](docs/skills/zionjs-test/SKILL.md) | Reproduce a bug or verify an implementation, build or archive. | Choosing and running WKE, interaction, drag-and-drop, rendering and relocation tests. Explains what each result establishes. |
| [zionjs-repo](docs/skills/zionjs-repo/SKILL.md) | Review changes, commit, push, manage tags or publish GitHub releases. | Scope, secret checks, tracked binaries, license inventory, remote commit and asset verification. |
| [zionjs-website](docs/skills/zionjs-website/SKILL.md) | Maintain READMEs, API docs, tutorials, screenshots and GitHub Pages. | English and Chinese sources, sample verification, separate website checkout and live deployment checks. |

For a new control, start with the template skill, run the relevant tests and update the reference. A parser change also needs the build skill. For a release, read the repo skill before changing public state.

## Building application interfaces

Assume application developers have no CSS knowledge. They must be able to build and maintain screens using component APIs alone. Apply this rule to examples and tools as well as application screens.

1. Compose standard ZionJS components first. Express layout through XML layout tags and sizing, spacing and alignment attributes. Choose appearance through documented component parameters and themes.
2. Supply data and respond to component events through public callbacks. Keep page code independent of generated DOM structure, internal CSS classes and selectors. Do not use page stylesheets, inline styles or JavaScript style changes to reach inside controls.
3. When standard components cannot express a requirement, encapsulate it in an application-specific component. Compose existing controls inside it, keep any necessary CSS and interaction logic private, and expose meaningful parameters and events. A developer should be able to reuse or adjust it without reading its CSS.

## Background testing

Keep the user's desktop undisturbed. Follow [the test skill](docs/skills/zionjs-test/SKILL.md) before launching any host, smoke test, capture or SDK packaging job. Use static or offscreen checks first. Never activate windows, move the pointer, take keyboard focus or switch desktops on the user's session without explicit permission for that test. Build and release requests alone do not grant permission. Report any unverified interaction separately.

## Project decisions

- Work from the repository root. Check the branch, index and working tree first. Preserve unrelated edits. Default to x64 Release for verification.
- Implement the current contract directly. Update in-tree callers and examples. Add legacy aliases, fallbacks or migration guides only when requested.
- Keep framework mechanisms generic. Components own their rendering and interaction. Application code supplies data, declares layouts and handles events.
- Write repository instructions and skills in English. Keep the English README as the entry point and maintain its Chinese companion and both website languages for public behavior changes.
- Treat building, packaging, committing, pushing, deploying Pages and creating a GitHub Release as distinct operations. Run only the operations in scope. Report observed results and remaining gaps separately.

## Public repository and privacy

Keep passwords, keys, tokens, cookies, authorization headers, private URLs and personal settings out of code, command arguments, transcripts, screenshots, generated HTML, archives and public messages. Use an authenticated client or credential manager. Check access without printing credentials. Inspect the outgoing commits and generated artifacts, including metadata. Report suspicious files by path and category only. Stop the affected publication if a secret is found and follow the [repository skill](docs/skills/zionjs-repo/SKILL.md).
