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

## Debug JavaScript and template Lua {#sources}

Run `bin/tests.exe debug/debug.xml` and press **F12**, or open `bin/tests/debug/debug.xml` in `zdevtools.exe`. Choose **Sources**. The file list shows the source snapshots used by the current window. Click a dark line number to toggle a breakpoint. Plain XML or HTML tags have no script location. A tag with a Lua expression can have a breakpoint. Click a stack frame to see its source and locals.

1. Select `debug.js`, click line 4, and click **External JS** in the target. In the paused frame, enter `value + 5` and press Enter to see 45. **Step over** changes the local from 40 to 42. Choose **Resume**.
2. Select `debug.xml`. Line 21 belongs to **XML script**. Line 12 belongs to the embedded `canRun` function called by **Embedded function**. Set each breakpoint and trigger the matching button.
3. Open `components/debugcounter.zut`. Set a breakpoint on line 17 and click **ZUT 21**. This is the JavaScript registered by the component.
4. In the same file, click line 6 and choose **Replay Lua**. The local `count` starts at 5. Step over to line 7 to see 7. The replay renders the original XML and component catalogue again, discarding the resulting HTML. It leaves the live DOM and application JavaScript untouched.

To debug startup, set a Lua breakpoint on line 6 of `debugcounter.zut` and a JS breakpoint on line 2 of `debug.js`. Press **Ctrl+R**. The real render stops in Lua first. Resume with F5 to enter the JS ready callback. Both F12 and the standalone preview prepare the breakpoints before loading the new page. An event handler still needs its event.

JS stops use WKE 1.3.1.5. A filled JS entry indicates a registered script location, not proof that a statement will execute. A hollow entry has no matching script yet. Lua stops use the template compiler's line map and apply during both reload and replay. JS frame expressions can run real application code. Close the inspector to release the process's single WKE debugging session. A standalone preview rebinds breakpoints by filename and line on reload. Set them again if edits move the code.

<!-- LUA_SHOT -->

### Inspect and change a variable

While paused, hover over a local variable or a field such as `item.tag` in the selected frame. The tip shows the name, type and value. The tip opens in read-only mode. Click the pencil to edit, then press Enter or choose **Apply**. Escape cancels. Numbers, booleans and single-line strings keep their original type. Enter strings without surrounding quotes. Expand objects and Lua tables only in **Locals**. Click an arrow to load fields and methods. Click a field marked with a pencil to change its value. Methods and accessors are read-only. Hovering over a variable does not execute the surrounding expression.

For example, pause at line 4 of JS and expand the local object item. Change its extra field from 0 to 8, then resume. The object's add method returns 50 instead of 42.

In the example, pause on line 4 of `debug.js`, change `value` from 40 to 70 and resume. The page displays 72. During Lua replay, change `count` on line 6 from 5 to 18 and step over to see 20. Changes affect the current execution only. A replay does not replace the page or edit files.

<!-- JS_SHOT -->

### Debugging shortcuts

Elements and Sources share one DevTools window. Press **F12** in a debug-enabled target to open or focus DevTools. In DevTools, click **Sources** or press **F12** to switch views. Resume execution before returning to Elements.

- **F9** toggles a breakpoint on the selected line. Click its code first, or click a line number directly. **Ctrl+Shift+F9** clears all breakpoints.
- **Ctrl+R** reloads the target from Elements or Sources. With F12 open, the target window also accepts the shortcut. Resume execution before reloading.
- **F5** continues execution in Sources. In the standalone Elements view, F5 reloads the preview.
- **F10**, **F11** and **Shift+F11** step over, into and out.
- **Ctrl+Alt+Break** requests a pause at the next JS statement. **Shift+F5** ends debugging and returns to Elements without closing the application.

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

Both modes use `bin/zionjs/devtools/`. The DLL loads the inspector on demand without starting another EXE. Use the standalone tool to open other XML files, supply mock replies and hot-reload a preview. In attached mode, a manual reload rereads XML, templates and scripts in the same window. Page scripts run again and unsaved page state can be lost. Drag the dividers between files, code and the side panel, or resize Call stack, Locals and Breakpoints vertically.

The inspector saves its normal position, size and the divider positions for both views in `zdevtools.ini` beside the running EXE. The directory must be writable to retain changes. Starting the standalone tool does not reopen a previous file.

### Inspect the running ZTrayIt application

Exit an existing ZTrayIt instance from its tray menu, then run this command from the extracted application directory.

```powershell
.\ztrayit.exe --enable-devtools
```

The inspector opens at startup. The window uses its actual settings and native callbacks. No `mock.json` is loaded. Close the inspector and press **F12** in the app to reopen it. The switch applies to this ZionJS session only and is off by default.

In **Elements**, choose **Pick** and click the square beside **Single-click tray icon to activate**. The XML tree selects line 25 of `app.xml`. Run `$0.name` in **Console** to see `singleClickActivate`. In this capture the square is 13 pixels wide, while the full control including its label is 185 pixels wide.

<!-- TRAY_INSPECT -->

In **Sources**, find `view.js`, click line 24 and press **Ctrl+R**. ZTrayIt pauses while binding checkbox tooltips. Compare `key` and `token` in **Locals**. The option `singleClickActivate` becomes `single-click-activate`, which the highlighted line uses to look up `tip.single-click-activate`. This loop runs for each option. Remove the breakpoint and press **F5** to continue.

<!-- TRAY_SHOT -->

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
