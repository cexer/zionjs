**Dynamic bindings let one template or menu adapt to the current record without duplicating markup.** There are two moments to decide something: when ZUT compiles the template into HTML (Lua: `#{...}`, `?{...}`, `if="?{...}"`) and when a component reads a condition at runtime. This guide covers the second one: attributes whose value starts with `eval:`, `attr:` or `call:`.

## Why bindings exist

A row-independent template cannot know whether a specific menu item is enabled, visible or checked. The compiler preserves runtime decisions by moving such attributes out of ordinary HTML attributes and into `context.bindings`; the root element receives names such as `disabled-if="eval:data.locked"`. A component decides when to ask for them with `ZUI.resolve(dom, name, data, fallback)`.

- The template stays static and shared; data decides the result per row and per opening.
- No code from XML runs at compile time. Lua only records the binding; JavaScript runs only when the component resolves it.
- If an attribute is a plain string such as `disabled="true"`, the template emits the HTML attribute; no runtime call is involved.

## Three binding sources

| Form | What it does | Inputs and result | Use when |
| --- | --- | --- | --- |
| `eval:expression` | Runs a trusted JavaScript expression. | `data` is the caller's record; `this` is the root element. Functions are cached by expression text. | The decision depends on record fields or live element state. |
| `attr:name` | Reads an HTML attribute from the root element. | Returns the attribute string, or `null` when missing. `"false"` is still a truthy string. | The markup already carries a command or flag attribute (for example `invoke`). |
| `call:functionName` | Calls a named function found in a private embedded script scope, then the window global scope. | Called as `fn.call(dom, dom, data)`. A function name only—no parentheses or paths. Missing local names fall back to globals; exceptions never retry the global. | You need a reusable predicate in a direct `<script embed="true">` child. |

## Example: one menu, several states

A listbox row can show a `Run` command that is disabled for locked rows, checked only for pinned rows, and visible whenever the button has an `invoke` command:

```xml
<item title="Run" command="run"
      visible="attr:invoke"
      disabled="eval:data &amp;&amp; data.locked"
      checked="call:isPinned">
  <script embed="true"><![CDATA[
    function isPinned(dom, data) {
        return !!data && data.pinned === true;
    }
  ]]></script>
</item>
```

The template maps `command="run"` to `invoke="run"`. `visible="attr:invoke"` reads `"run"` from the cloned button; `disabled="eval:..."` reads the current row; `checked="call:isPinned"` uses the local function cached per declaration. The generated button carries `visible-if`, `disabled-if` and `checked-if` attributes. In XML attributes always escape `&` and `<` (`&amp;&amp;`, `&lt;`); XML decodes them before JavaScript sees the expression.

## Writing safe expressions

- Keep templates trusted. `eval:` compiles JavaScript with `new Function` and runs it in the page. Never derive expressions from business data.
- Use explicit `data.field` names. Bare identifiers resolve to globals, which is rarely intended.
- Keep expressions side-effect free and quick. The result is recomputed when the component calls `ZUI.resolve`; the framework does not poll or cache values.
- Use WKE-compatible JavaScript. The embedded runtime is ES5-oriented; avoid modern syntax and APIs not present in old WebKit.
- Prefer `attr:` for HTML attributes that are already set by the template, and `eval:this.value` / `eval:this.checked` for live control state (the HTML attribute can be stale after user edits).

## What a custom component does

Templates only store bindings; the owning component applies them. On a component root marked with `@{root}` (usually alongside `@{attributes}`), call:

```js
var locked = !!ZUI.resolve(dom, "disabled", record, false);
```

`dom` is the element carrying the `-if` attributes, `data` is supplied by the caller, and the fourth argument is returned only when no binding exists (including `false`, `0`, `null`). Failures throw an error that includes the element id/invoke name, attribute and expression. A component can use the same mechanism for `visible`, `checked`, `selected` or its own custom property names; writing `visible="eval:..."` alone does not change every control—each component decides which attributes it resolves and when.

Menu items are the built-in consumer: each `menubox` opening resolves the item's bindings against the triggering row, applies visibility/disabled/checked state to the cloned button and skips an item whose binding throws while logging the failure. For two-instance state, shared functions and events, see [Components & business integration](components.html); for template-side Lua decisions and `@{root}` placement, see [Template authoring](templates.html); for the exact signature, see [`ZUI.resolve`](javascript.html#ZUI.resolve).
