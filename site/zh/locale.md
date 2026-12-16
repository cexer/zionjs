## 选择显示语言

```c
const char* os = zionjsGetOSLanguage();
const char* lang = strncmp(os, "zh", 2) == 0 ? "zh_CN" : "en_US";
if (!zionjsLoadTranslateTable("app/zh_CN.xml") ||
    !zionjsLoadTranslateTable("app/en_US.xml") ||
    !zionjsSetTranslateLanuage(lang)) return 1;
```

strncmp 需要 string.h。当前 ABI 设置函数拼作 Lanuage。创建窗口前可以加载多份语言表。已保存的语言选择应优先。系统显示语言返回借用字符串，如 zh_TW、fr_FR，与当前选中的译表独立。

```xml
<Lang name="zh_CN"><Strings>
  <S key="save">保存</S>
</Strings></Lang>
```

声明按钮时写 `<zui-button label="save"/>`。C 调用 zionjsGetTranslateString(key, fallback, NULL)，JS 用 ZionJS.i18n(key, fallback) 实时查宿主，第三个参数可指定语言。ZionJS.translateTable(lang) 返回整张键值表对象。ZI18N.t 读取页面缓存。动态行在 languageChanged 回调里重新生成。

## 主题

缺省主题为 win98，声明 theme="default" 或调用 ZionJS.theme("default") 切换主题。自定义 ink.css 放在 zionjs/themes 下并指定 ink。使用 ES5，在实际 WKE 中检查悬停、缩放、字体、长文本及滚动。
