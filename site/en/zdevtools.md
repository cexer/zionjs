## Find out why a control has its current size {#inspect}

Open `bin/zdevtools.exe` in the extracted [Windows x64 SDK](https://github.com/cexer/zionjs/releases/latest). The inspector starts empty. Open `bin/tests/gallary.xml` to launch the gallery in a separate window. The gallery renders your UI in WKE. The inspector connects each visible instance to its XML declaration, component template and live DOM.

1. Click **Pick** or press **Ctrl+Shift+C**. Move over the search field at the top of the gallery and click it. The blue outline stays on the field. Escape cancels picking.
2. Read the selected line in [gallary.xml](bin/tests/gallary.xml). The editbox has an ID and a placeholder, but no width.
3. Look at **Props**. The horizontal layout gives the field the remaining width. The rule is `fill (default)`. In this capture the outer box measures 598 × 30 CSS pixels. Two 1px borders and 4px padding on each side leave 588px for the content.
4. Resize the preview. The current width changes while the declaration stays the same. Drag the inspector dividers to give the tree, details, properties or log more room.

<!-- INSPECTOR -->

The same declaration can create several instances. Hover over a tree row to outline its first visible instance in orange. Use **Pick** to select a particular repeated row. Open a lazy tab before picking one of its controls. A node created entirely by JavaScript may only have a source location on an ancestor.

## Follow a value from XML to the screen {#props}

| View | What to look for |
| --- | --- |
| XML tree | Filter by tag or ID. Numbers refer to lines in the entry XML. |
| Details | Compare the original declaration with the rendered HTML. The diagram shows margin, border, padding and content. Click a file link to open the associated editor. |
| Props | Compare declared values, recorded layout decisions and the measured component root. A dash means no value was recorded. Private JS variables are outside this view. |
| CSS | Inspect inline styles, matched selectors, active pseudo-classes, file names and `!important`. Changing a shared rule affects every match. |
| Computed | Search the final WKE values, including inherited properties. Editing one creates an inline override on the picked element. |

Try double-clicking the current width and typing `240`. The preview updates as you type. Enter or leaving the cell keeps a valid edit. Escape cancels the current change. Invalid input rolls back on blur. **Add** creates a new attribute or inline property. **Remove** clears one.

Edits are temporary. The original XML stays intact. Changing x or y translates one instance without reallocating its siblings. A subsequent layout can replace inline dimensions. To change a Lua-only parameter, edit the XML or ZUT and save it.

## Trace an action and run JavaScript {#console}

Open **Events**, type `command` in the filter, then click an action in the preview with picking off. Select an event to locate its emitter while that instance is mounted. The log distinguishes DOM input, jQuery events, component notifications, framework signals and host calls. Move and scroll events are sampled. Pause stops appending events. Each stream retains up to 1,000 entries.

Pick the search field again. In **Console**, enter the following expression.

```js
[$0.id, $0.offsetWidth, $0.offsetHeight]
```

The first value should be `"filter"`. The other two depend on the preview size. The console executes JavaScript in the target page. `$0` refers to the selected DOM element. Use Shift+Enter for another line and Enter to run. Up and Down recall single-line commands. Preview console calls and errors appear here. Inspector diagnostics appear under Events.

Only open trusted projects and execute commands you understand. Reloading runs the project's scripts again. Use synthetic data when sharing screenshots or logs.

## Open a project and reload edits {#reload}

Drop a local XML file onto either window or choose **Open XML**. To open the SDK's smaller sample directly, run this command from the extracted SDK root.

```powershell
.\bin\zdevtools.exe .\bin\tests\overview.xml
```

With **Auto reload** enabled, saving the XML or a nearby ZUT, JS or CSS file rebuilds the preview in memory. Changes are grouped over 220ms. A failed load leaves the previous working preview available. Check Events, fix the file and save again. F5 reloads manually. The tool attempts to restore the active tab. Form drafts, temporary edits and JavaScript state do not persist.

The inspector starts in Win98 and chooses Chinese or English from Windows. Use **Tool** for its own language and theme. Use **Preview** to compare the target across languages and themes. The target needs the corresponding translation tables.

## Preview a project that calls native code {#mock}

The inspector supplies JSON replies to application methods. Put a UTF-8 `mock.json` next to the entry XML, with one key per method. For a page that calls `ZionJS.call("getProfiles")`, try the following file.

```json
{
  "getProfiles": {
    "profiles": [
      { "name": "Editor", "windowCount": 1 },
      { "name": "Notes", "windowCount": 0 }
    ]
  }
}
```

An explicit `--mock path.json` overrides the sibling file. For a complete example, download [ZTrayIt](https://github.com/cexer/ztrayit) and keep its [app.xml](https://github.com/cexer/ztrayit/blob/master/bin/ui/app.xml), [mock.json](https://github.com/cexer/ztrayit/blob/master/bin/ui/mock.json), scripts and language files together. Open the XML and select **Profiles**. Pick the delete button on the fifth row. Its declaration is shared with the first row, but its instance number and rectangle differ. The inspector uses simulated records and does not launch the ZTrayIt tray process.

## Inspect a running window with F12 {#f12}

Open `bin/tests.exe`, change a field and press **F12**. The inspector reads the existing window, including its current values, XML tree and event stream. Console expressions run in that page and can call the real host. Enable this only for trusted development sessions. Closing the inspector leaves the application running. Closing the target closes its inspector.

Both modes use `bin/zionjs/devtools/`. The DLL loads the inspector on demand without starting another EXE. Use the standalone tool to open other XML files, supply mock replies and hot-reload a preview. The attached inspector leaves window creation and reloading to the application.

The inspector saves its normal position, size and three divider positions in `zdevtools.ini` beside the running EXE. The directory must be writable to retain changes. Starting the standalone tool does not reopen a previous file.

### Inspect the running ZTrayIt application

Exit an existing ZTrayIt instance from its tray menu, then run this command from the extracted application directory.

```powershell
.\ztrayit.exe --enable-devtools
```

The inspector opens at startup. Choose **Pick**, click a control and enter `$0.id` in Console. The window uses its actual settings and native callbacks. No `mock.json` is loaded. Close the inspector and press **F12** in the app to reopen it. The switch applies to this ZionJS session only and is off by default.

## Enable instrumentation from C {#host}

Call `zionjsEnableDevTools(1)` before creating the target. Restore the previous setting afterwards to limit instrumentation to that window. Press F12 or call `int zionjsOpenDevTools(ZionJSWindow* window)` from a menu on the owning UI thread. The function opens or focuses that window’s inspector. It returns 1 on success, or 0 for an invalid or uninstrumented window or missing resources. Read `zionjsGetLastError()` for the reason.

For a custom host, set the default on the UI thread before creating the window. Start with initialized [window options](bridge.html).

```c
int previous = zionjsIsDevToolsEnabled();
zionjsEnableDevTools(1);
ZionJSWindow *window = zionjsCreateWindow(&options);
zionjsEnableDevTools(previous);
if (!window) {
    fprintf(stderr, "%s\n", zionjsGetLastError());
    return 1;
}
/* Optional menu action on the UI thread. Returns 1 on success, 0 on failure. */
if (window && !zionjsOpenDevTools(window))
    fprintf(stderr, "%s\n", zionjsGetLastError());
```

The default is off. Each window samples it once. Enabling instrumentation adds source markers and the probe and bypasses the HTML cache. It does not launch the inspector or attach to an existing process. Independently, `options.preview = 1` accepts an absolute local XML path and disables disk caching. See the [C API](api.html) and [deployment guide](release.html).
