A translation table maps stable keys to the words shown in one language. The C host loads tables and chooses a language. XML identifies which keys a control uses, and JavaScript looks up text for dynamic content.

## Concept and transfer chain

Localization has three owners and one fallback chain:

| Owner | What it owns | API |
| --- | --- | --- |
| **C host** | Loads language XML tables, selects the active language, broadcasts changes | `zionjsLoadTranslateTable`, `zionjsSetTranslateLanuage`, `zionjsGetOSLanguage` |
| **Markup** | References keys for captions, placeholders and tooltips | `label="save"`, `title="key"`, `placeholder="key"`, `tooltip="key"` |
| **Page runtime** | Applies tables to DOM, caches current dictionary, provides fallbacks to dynamic JS | `ZI18N.get/text/has/table/init/apply`, `ZT(key, fallback)`, `ZUI.translate` |

Lookup order is: native table selected in C → page supplementary dictionary (`ZI18N.init`) → built-in defaults (`button.ok`/`button.cancel`) → caller fallback → key itself. If a requested language was never loaded, the host falls back to the loaded `en_US` table; if neither exists, switching fails and the previous language remains. Changing the language keeps existing DOM nodes and edit state; build custom strings in a `languageChanged` listener.

The four steps below move from a pair of tables to runtime lookups and language switching. Complete signatures are in the [C API reference](api.html) and [`ZI18N`/`ZionJS.on`](javascript.html#group-ZI18N).

## 1. Define a key in both languages

Save the following files in UTF-8. Start with `bin/app/en_US.xml`.

```xml
<Lang name="en_US"><Strings>
  <S key="save">Save</S>
</Strings></Lang>
```

Then save `bin/app/zh_CN.xml`. The language and text change, but the key stays the same.

```xml
<Lang name="zh_CN"><Strings>
  <S key="save">保存</S>
</Strings></Lang>
```

## 2. Load tables and select a language in C

Add `#include <string.h>` to the [C example](bridge.html). Insert these statements in `main` before creating the window. This example selects Simplified Chinese on a Chinese system and English otherwise. If the user saved a preference, use it first.

```c
const char* os = zionjsGetOSLanguage();
const char* lang = strncmp(os, "zh", 2) == 0 ? "zh_CN" : "en_US";
if (!zionjsLoadTranslateTable("app/en_US.xml")) return 1;
if (!zionjsLoadTranslateTable("app/zh_CN.xml")) return 1;
if (!zionjsSetTranslateLanuage(lang)) return 1;
const char* caption = zionjsGetTranslateString("save", "Save", NULL);
if (caption) puts(caption);
```

Multiple tables can stay loaded. Selection is a separate call. The exact exported spelling is `zionjsSetTranslateLanuage`. Passing NULL as the third argument to `zionjsGetTranslateString` uses the current language. Copy the result before another lookup.

## 3. Display the translated text

Use the key as the button label in your window XML. The same button shows Save in English and 保存 in Chinese.

```xml
<window title="Example" buttons="close">
  <vlayout padding="12">
    <pushbutton height="30" label="save"/>
  </vlayout>
</window>
```

## 4. Read dynamic text and handle language changes

`ZI18N.get` queries C synchronously. `ZI18N.text` reads the current page cache. `ZI18N.table` fetches a complete table for a language.

```js
ZionJS.ready(function () {
    var live = ZI18N.get("save", "Save");
    var cached = ZI18N.text("save", "Save");
    var english = ZI18N.table("en_US");
    console.log(live, cached, english && english.save);
    ZionJS.on("languageChanged", function (lang) {
        console.log(lang, ZI18N.text("save", "Save"));
    });
});
```

When the host changes the language, the framework refreshes the cache and translates declared controls before calling `languageChanged`. Rebuild labels created by your own JavaScript there.

## Missing languages and missing keys

When the requested language is unavailable, selection and lookup use the loaded `en_US` table. If neither is available, switching fails and the current language is retained. If the selected table exists but lacks a key, lookup returns the supplied fallback or the key itself.
