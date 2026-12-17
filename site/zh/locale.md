请求的语言未加载时，切换语言、查询译表和读取文本均使用已加载的 en_US。两张表均缺失时切换失败，当前语言不变。已加载表中缺少单个键时，返回调用者的默认值或键名。

## 选择显示语言

```c
const char* os = zionjsGetOSLanguage();
const char* lang = strncmp(os, "zh", 2) == 0 ? "zh_CN" : "en_US";
if (!zionjsLoadTranslateTable("app/en_US.xml")) return 1;
zionjsLoadTranslateTable("app/zh_CN.xml");
if (!zionjsSetTranslateLanuage(lang)) return 1;
```

strncmp 需要 string.h。当前 ABI 设置函数拼作 Lanuage。创建窗口前可以加载多份语言表。已保存的语言选择应优先。系统显示语言返回借用字符串，如 zh_TW、fr_FR，与当前选中的译表独立。

```xml
<Lang name="zh_CN"><Strings>
  <S key="save">保存</S>
</Strings></Lang>
```

声明按钮时写 `<zui-button label="save"/>`。C 调用 zionjsGetTranslateString(key, fallback, NULL)，JS 用 ZionJS.i18n(key, fallback) 实时查宿主，第三个参数可指定语言。ZionJS.translateTable(lang) 返回整张键值表对象。ZI18N.t 读取页面缓存。动态行在 languageChanged 回调里重新生成。

## 主题

缺省主题为 Win98。使用 `theme="winxp"` 或 `ZionJS.theme("winxp")` 切换至 Windows XP。声明 theme="default" 或调用 ZionJS.theme("default") 切换主题。自定义 ink.css 放在 zionjs/themes 下并指定 ink。使用 ES5，在实际 WKE 中检查悬停、缩放、字体、长文本及滚动。
