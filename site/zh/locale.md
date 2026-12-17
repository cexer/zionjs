一张译表把固定的键名映射到一种语言的文字。C 宿主加载译表并选择语言，XML 声明控件使用哪些键，JavaScript 负责查询动态内容所需的文字。

## 1. 给同一个键准备两种译文

使用 UTF-8 保存以下文件。先写 `bin/app/en_US.xml`。

```xml
<Lang name="en_US"><Strings>
  <S key="save">Save</S>
</Strings></Lang>
```

再写 `bin/app/zh_CN.xml`。语言名和显示文字不同，键名保持一致。

```xml
<Lang name="zh_CN"><Strings>
  <S key="save">保存</S>
</Strings></Lang>
```

## 2. 在 C 中加载译表并选择语言

给 [C 示例](bridge.html) 加上 `#include <string.h>`。在 `main` 创建窗口前插入以下代码。示例在中文系统选择简体中文，其他系统选择英文。如果应用保存了用户的语言选择，优先使用该选择。

```c
const char* os = zionjsGetOSLanguage();
const char* lang = strncmp(os, "zh", 2) == 0 ? "zh_CN" : "en_US";
if (!zionjsLoadTranslateTable("app/en_US.xml")) return 1;
if (!zionjsLoadTranslateTable("app/zh_CN.xml")) return 1;
if (!zionjsSetTranslateLanuage(lang)) return 1;
const char* caption = zionjsGetTranslateString("save", "Save", NULL);
if (caption) puts(caption);
```

加载后，多份译表可以同时常驻内存。加载和选择是两个步骤。设置语言的导出名实际拼写为 `zionjsSetTranslateLanuage`。查询单条译文时，第三个参数传 NULL 表示当前语言。若要长期使用，下一次查询前先复制返回值。

## 3. 在控件中显示译文

在窗口 XML 中将键名写到按钮的 `label` 属性。同一个按钮在中文界面显示“保存”，英文界面显示“Save”。

```xml
<window title="Example" buttons="close">
  <vlayout padding="12">
    <pushbutton height="30" label="save"/>
  </vlayout>
</window>
```

## 4. 查询动态文字，响应语言切换

`ZionJS.i18n` 同步查询 C 层。`ZI18N.t` 直接读取当前页面缓存。`ZionJS.translateTable` 可以获取指定语言的整张译表。

```js
ZionJS.ready(function () {
    var live = ZionJS.i18n("save", "Save");
    var cached = ZI18N.t("save", "Save");
    var english = ZionJS.translateTable("en_US");
    console.log(live, cached, english.save);
    ZionJS.on("languageChanged", function (lang) {
        console.log(lang, ZI18N.t("save", "Save"));
    });
});
```

宿主切换语言后，框架先更新页面缓存和声明式控件的译文，再调用 `languageChanged`。应用自己用 JavaScript 生成的行标题等文字，需要在这个事件里重新生成。

## 语言缺失与键名缺失

如果指定语言未加载，切换和查询会使用已加载的 `en_US` 表。两张表均不可用时，切换失败，当前语言保持不变。如果当前表存在但缺少某个键，查询返回传入的默认文字，未提供默认文字时返回键名。
