Language selection, table lookup and string lookup fall back to the loaded en_US table when a language is unavailable. Without either table, selection fails and the previous language stays active. Missing individual keys use the supplied default or the key itself.

## Pick a display language

```c
const char* os = zionjsGetOSLanguage();
const char* lang = strncmp(os, "zh", 2) == 0 ? "zh_CN" : "en_US";
if (!zionjsLoadTranslateTable("app/en_US.xml")) return 1;
zionjsLoadTranslateTable("app/zh_CN.xml");
if (!zionjsSetTranslateLanuage(lang)) return 1;
```

Include string.h for strncmp. The current ABI spells the setter Lanuage. Load tables before creating windows. A saved user choice should take precedence. OS language is a borrowed string such as zh_TW or fr_FR, independent of the selected table.

```xml
<Lang name="en_US"><Strings>
  <S key="save">Save</S>
</Strings></Lang>
```

Bind a caption with `<pushbutton label="save"/>`. Use zionjsGetTranslateString(key, fallback, NULL) in C or ZionJS.i18n(key, fallback) for live lookup. Pass an explicit locale for a different table. ZionJS.translateTable(lang) returns an object. ZI18N.t reads the local cache. Rebuild dynamic rows in a languageChanged handler.

## Themes

Omit theme for Win98. Set `theme="winxp"` or call `ZionJS.theme("winxp")` for Windows XP. Declare theme="default" or call ZionJS.theme("default"). Put custom CSS such as ink.css in zionjs/themes and select ink. Use ES5 and test hover, DPI, fonts, long labels and scrolling in the actual WKE build.
