# zdevtools

Use the x64 inspector with trusted local ZionJS windows. Build the solution with `build.bat r` and open `bin/zdevtools.exe`. It starts empty. To follow the gallery example, open `bin/tests/gallary.xml`. Drag an XML file onto either window, use **Open XML**, or pass the path on the command line. The XML root must be `window`. Existing XML and ZUT files need no annotations.

## Try ZTrayIt

From the ZionJS repository root, with ZTrayIt checked out under the sibling tools directory, run the following command in an interactive test session.

```powershell
.\bin\zdevtools.exe ..\..\tools\ztrayit\bin\ui\app.xml
```

The inspector reads the real XML, local scripts, styles and language files. The preview uses this SDK's framework and the mock replies stored in ZTrayIt at `bin/ui/mock.json`. Open **Profiles**, choose **Pick**, and click the delete button on the fifth row. The preview highlights that instance without dispatching the delete command. Compare it with the first row. Both map to the same declaration and template, but each has a distinct instance number.

## Workspace

The inspector starts in Win98 and chooses Simplified Chinese for Chinese systems or English otherwise. The **Tool** selectors change the inspector. The **Preview** selectors change the target independently. The target needs a translation table for each language. Themes come from the SDK themes directory.

Drag either vertical splitter to resize the XML tree, details or properties. Drag the horizontal splitter to resize the event and console area. The panes retain their sizes across tab switches. The layout reserves enough room for adjacent panes when the window shrinks.

Hover over an XML declaration to briefly outline its first visible instance in orange. Click to keep the selection in blue. The center pane shows the DOM box model in CSS pixels, including margin, border, padding and content. The right pane compares declared XML attributes with runtime values. For example, a width of 37 with a 4-pixel inset on each side leaves a 29-pixel box. A dash indicates that no corresponding value is available.

Click an XML or template link to request the system editor for that file. The XML line is shown for reference. Right-click a details block to copy its text or select all. The inspector does not write edits into the source files.

## Properties and CSS

The right pane follows the selected element. Switch views without changing the preview.

- **Props** compares the XML declaration, the layout rule and the measured value. For example, a horizontal layout may assign 257 pixels to an item whose width is omitted. Its width row shows an empty declaration, `fill (default)` and 257. The parent also controls the cross-axis stretch. A splitter can override a declared width through `intrinsic-width`. The engine records these inputs during layout. A blank rule means there is no recorded decision for that property. The inspector cannot discover arbitrary defaults held in a component's private code.
- **CSS** lists inline declarations and author rules that WKE currently matches against the actual selected element. It includes active pseudo-classes and `!important`. Click a local stylesheet path to request the system editor. An empty CSS rule marks each file boundary in debug mode so combined sheets retain their source names. The list does not try to decide cascade winners.
- **Computed** shows the final values exposed by WKE, including inherited values. Use the filter to search for a property or value. For example, search for `color` and compare the result with the declarations under CSS.

Only the open CSS view reads style information. These views follow the inspected DOM element even when its enclosing component provides the XML declaration.

## Live edits

All three tabs use listbox rows. Double-click an editable value in **Props**, **CSS** or **Computed**. A single editbox opens inside the cell and retains the caret while the preview updates. Press Enter to keep the value or Escape to cancel the current edit. Leaving the cell keeps a valid change and rolls back invalid input. **Remove** clears a declaration. **Add** opens a separate name and value pair for a new attribute or inline style.

- The x and y values are coordinates in CSS pixels. Editing one temporarily translates the component from its layout position. Siblings keep their allocation. Remove the override to restore that axis. Changing an ID can affect scripts and selectors that refer to it.
- Attribute edits apply to the selected instance's DOM root. For example, set the fifth delete button's width to 70. Its original declaration stays at 37 and its measured width becomes 62. The layout rule shows the temporary value. Attributes consumed only by Lua require an XML edit and reload.
- Editing a stylesheet rule affects every matching element. Editing a computed property or adding a CSS property creates an inline override on the selected element. Normal cascade rules apply. The next layout can replace inline dimensions.
- A preview reload discards changes. Editing does not save project files.

## Console

Use the lower tabs to switch between **Events** and **Console**. The console shows preview messages, results and exceptions. The inspector’s own diagnostics go to Events. Enter runs JavaScript in the current preview. Shift+Enter adds a line and the arrow keys recall single-line history. The selected DOM element is available as `$0`.

```js
console.log($0.tagName)
$0.getBoundingClientRect().width
```

Commands run in the preview page and can change its state or call its host. Run only code you trust. Commands and output stay in the tool window until cleared or closed.

## Inspect and trace

- **Pick** or **Ctrl+Shift+C** toggles picking. Move over the preview to see a rectangle. Click to lock it. Escape cancels picking. Coordinates are CSS pixels relative to the preview viewport.
- Filter the tree by tag or ID. Selecting a declaration shows its XML and looks up the first visible instance. Activate a lazy tab before trying to select its contents. Click an event to inspect the specific emitting instance while it is still mounted.
- The details pane shows the XML file and line, normalized declaration, template file when available, DOM path and current HTML. For a template's internal markup, the closest mapped root owns the declaration. A component with multiple independent roots maps its first emitted element. Pure JS nodes and template-only defaults may lack an XML declaration.
- The log includes DOM input and pointer activity, jQuery triggers, component events, framework signals, host calls and diagnostic events. Console output is kept separately. It omits raw keystrokes and input payloads. XML, rendered markup and application logs can still contain private information. Use synthetic data. High-frequency motion and scrolling are sampled. The probe queues up to 500 records per batch and reports dropped records. The two streams retain 1,000 entries each. Pause stops appending to the display. Private callbacks that dispatch no event are outside the trace.

## Refresh and mock data

Auto reload watches the entry directory, framework resources, tool assets and applicable language and mock directories. Changes are debounced for 220 ms. Keep unrelated high-churn files outside those trees. Reload or F5 in the inspector also retries a failed load.

A new preview compiles in memory and replaces the previous window after startup succeeds. An invalid edit leaves the previous preview available. A successful reload attempts to restore the visible tab by its page name. This may trigger the normal tab action. Other JavaScript state, form edits and prior instance IDs do not persist. Use a trusted local project. Its scripts execute on each reload.

The host reads a UTF-8 JSON object mapping native method names to fixed JSON replies. Place `mock.json` in the directory containing the entry XML. An explicit `--mock path.json` takes precedence. Keep application fixtures in the application repository. An unhandled application method returns `{"ok":false}`. This preview does not run the application's native code, update real tray icons or save the application's settings.

## Inspect a running window with F12

Open `bin/tests.exe`, change a field and press **F12**. The inspector reads the existing window, including its current values, XML tree and event stream. Console expressions run in that page and can call the real host. Enable this only for trusted development sessions. Closing the inspector leaves the application running. Closing the target closes its inspector.

Both modes use `bin/zionjs/devtools/`. The DLL loads the inspector on demand without starting another EXE. Use the standalone tool to open other XML files, supply mock replies and hot-reload a preview. The attached inspector leaves window creation and reloading to the application.

The inspector saves its normal position, size and three divider positions in `zdevtools.ini` beside the running EXE. The directory must be writable to retain changes. Starting the standalone tool does not reopen a previous file.

### Inspect the running ZTrayIt application

Exit an existing ZTrayIt instance from its tray menu, then run this command from the extracted application directory.

```powershell
.\ztrayit.exe --enable-devtools
```

The inspector opens at startup. Choose **Pick**, click a control and enter `$0.id` in Console. The window uses its actual settings and native callbacks. No `mock.json` is loaded. Close the inspector and press **F12** in the app to reopen it. The switch applies to this ZionJS session only and is off by default.

## Debug window creation

Call `zionjsEnableDevTools(1)` before creating the target. Restore the previous setting afterwards to limit instrumentation to that window. Press F12 or call `int zionjsOpenDevTools(ZionJSWindow* window)` from a menu on the owning UI thread. The function opens or focuses that window’s inspector. It returns 1 on success, or 0 for an invalid or uninstrumented window or missing resources. Read `zionjsGetLastError()` for the reason.

The process default is off. Set it on the UI thread before creating a window. The inspector enables the probe only for its preview windows.

```c
int previous = zionjsIsDevToolsEnabled();
zionjsEnableDevTools(1);
ZionJSWindow *preview = zionjsCreateWindow(&options);
zionjsEnableDevTools(previous);
/* Optional menu action on the UI thread. Returns 1 on success, 0 on failure. */
if (preview && !zionjsOpenDevTools(preview))
    fprintf(stderr, "%s\n", zionjsGetLastError());
```

With debugging enabled the document bypasses the HTML cache, marks emitted nodes and loads `bin/zionjs/devtools.js`. Ordinary windows keep the standard compiler output. The switch alone does not start the inspector or attach to another process. The independent `options.preview` flag accepts absolute local XML paths and disables disk caching.

## Background verification

From a built source checkout, run `python -B tests/devtools.py` for hidden-window gate, cache and event checks. Pass the path to ZTrayIt's XML as an optional argument for the row inspection test. Run `python -B tests/devtools_desktop.py` with pywin32 for actual file watching, failed reload recovery and file drops on a private desktop. Passing the same XML path adds the ZTrayIt drag-and-drop case. Neither test switches the input desktop.
