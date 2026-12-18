**A ZionJS theme is one CSS file.** To create a new look for the existing controls, add a file in `bin/zionjs/themes/`. The template compiler, JavaScript and native code stay the same. A window selects the file by name.

## 1. Choose a starting point

The same gallery XML is shown below. Select a theme to compare the title bar, buttons, field borders, tabs and scrollbars.

<!-- GALLERY_PREVIEW -->

- [win98.css](bin/zionjs/themes/win98.css) uses compact controls and raised edges. Omitting `theme` selects this theme.
- [winxp.css](bin/zionjs/themes/winxp.css) uses a blue title bar and rounded upper corners. The host composites the transparent corners.
- [default.css](bin/zionjs/themes/default.css) is the Modern theme. Its name is `default` even though an unspecified theme selects Win98.

## 2. Create ink.css

We will make a teal theme called `ink`. Copy `default.css` to `ink.css` in the same folder. Append the following rules to the copy. This gives every control a complete starting style while keeping the original theme intact.

```css
body.ink {
    background: #edf5f3;
    color: #173c38;
    font: 13px/1.4 "Segoe UI", "Microsoft YaHei UI", sans-serif;
    border: 1px solid #285f56;
}

.ink .zui-titlebar {
    background: #12584f;
    color: white;
    height: 38px;
    line-height: 38px;
}

.ink fieldset {
    background: white;
    border: 1px solid #afccc5;
    border-radius: 6px;
}
.ink legend { color: #12584f; }

.ink input[type=text], .ink select, .ink textarea {
    background: white;
    color: #173c38;
    border: 1px solid #769e96;
}
.ink input[type=text]:focus, .ink select:focus, .ink textarea:focus {
    outline: 2px solid #287969;
}

.ink button.primary, .ink .zui-tabstrip button.selected {
    background: #126655;
    border: 1px solid #095140;
    color: white;
}
.ink button.primary:hover { background: #187d69; }
.ink button.primary:active { background: #084739; }
.ink button.primary:disabled {
    background: #dbe6e2;
    color: #526963;
    border-color: #bdcec8;
}
```

The filename sets the theme name. Loading `ink.css` sets `body`’s class to `ink`. A selector such as `.ink .zui-titlebar` matches the generated title bar. When copying a theme with a prefix such as `.winxp`, change that prefix to `.ink` throughout the copy.

Each window loads the shared [ui.css](bin/zionjs/ui.css), then one theme, then application styles. A theme switch replaces the theme stylesheet. Rules from the previous theme do not remain. A later application rule with equal specificity can override a theme rule.

## 3. Preview the theme in a window

Save this as `ink.xml`. Start `bin/tests.exe` and drop the file on its window. The preview reads `ink.css` from the host’s `zionjs/themes/` directory. You should see a teal title bar, a white group and a green Save button.

```xml
<window title="Ink" theme="ink" buttons="min|max|close" size="480x320">
  <vlayout padding="16" spacing="12">
    <groupbox label="Project" axis="vertical" padding="24 12 12" spacing="8">
      <static for="name" height="22">Name</static>
      <editbox id="name" value="Atlas" height="30"/>
    </groupbox>
    <hlayout height="32" spacing="8">
      <pushbutton>Cancel</pushbutton>
      <pushbutton class="primary">Save</pushbutton>
    </hlayout>
  </vlayout>
</window>
```

Use the name without the extension in `theme="ink"`. Letters A–Z, digits, underscores and hyphens are valid. To check an edit, save the CSS and reopen the preview. There is no need to clear the HTML cache or rebuild the DLL.

## 4. Find the right selector

CSS matches the HTML produced by the template. Open the component reference and expand **Template**. The XML tag is the input to the template. Its generated HTML determines which selector to write.

- [pushbutton](button.html) produces `button`. Scope a primary action with `button.primary` to avoid recoloring title bar buttons.
- [editbox](input.html) uses `input[type=text]` for plain single-line text and `textarea` for editable multiline text. Read-only multiline output uses `pre`.
- [gridbox](grid.html) uses `.zui-gridbox th` for headers and `tr.selected td` for a selected row.
- [menubox](menu.html) uses `.zui-menubox button:hover`. [tabstrip](tabstrip.html) uses `.zui-tabstrip button.selected`.

Keep the arrangement of controls in XML. Put colors, fonts, borders and interaction states in the theme. If the title bar or buttons change height, recheck the hit area and text alignment.

## 5. Switch at runtime

The XML example needs no JavaScript. For an in-app theme picker, call the following in the selection handler after the page is ready.

```js
ZUI.theme("ink");
```

The host loads the CSS, updates the body class and refreshes layout. The application decides which themes to list and whether to remember the selection. [ZTrayIt](https://github.com/cexer/ztrayit/blob/master/bin/ui/view.js) demonstrates a picker backed by CSS files. The gallery’s Theme button cycles through the three built-ins.

## 6. Check the result in WKE

Tab into the edit box, hover and press Save, then add `disabled="true"` to the button and reopen the preview. Check Chinese text, long labels, narrow windows and scrollbars. WKE uses an older WebKit. Prefer tested properties from the bundled themes, including `-webkit-linear-gradient` and `-webkit-box-shadow` for beveled surfaces.
