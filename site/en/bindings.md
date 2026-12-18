## Dynamic attributes

A single menu can serve many rows. A completed job can show a check mark, while only incomplete jobs offer Run. Lua preserves the binding when it creates the page. The menu evaluates it against the clicked row each time it opens.

- `checked="true"` always shows the mark.
- `checked="eval:data.done"` reads the completion flag on the row.
- `visible="call:canRun"` calls a local or global function.
- `visible="attr:invoke"` reads the button's invoke attribute. A nonempty command is truthy.

### Choosing a source

**eval:** takes a trusted JavaScript expression. The framework caches the function, binds `this` to the current root DOM element and passes the business object as `data`. For example, `visible="eval:data &amp;&amp; !data.done"`. Escape & and < in XML attributes. Use syntax supported by WKE. There is no with block. Bare names can resolve to globals.

**attr:** reads an HTML attribute from the root. On an input, `attr:value` reads the declared value and `eval:this.value` reads the live edit. Missing attributes return null. The string "false" is truthy. Use an expression for explicit string comparisons.

**call:** takes a function name without parentheses. Define it in a direct `<script embed="true">` child with CDATA around the code. Each declaration has a private scope, so two items can both define canRun. Only a missing local function falls back to the current window's global function. A false return or exception never triggers a second call.

### Timing and errors

When the menu calls `canRun(dom, data)`, dom is the cloned button and data is the triggering record. The button is not yet in the popup. Avoid measuring it here. Return quickly and leave the business action to choose. A failed evaluation skips that item and logs the control and attribute.

In custom templates, place `@{root}` on the element that carries dynamic bindings. Keep `@{attributes}` on the element receiving ordinary attributes. Call `ZUI.resolve(dom, name, data, fallback)` when the component needs a value. Missing data is undefined. The framework does not poll or implement arbitrary component behavior. Use trusted XML and ZUT only. Pass business data as arguments, never as executable source.
