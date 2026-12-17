## 从声明到 DOM

在 zionjs/components 下放 counter.zut，根标签为 counter。每个文件定义一个组件。内部 template 使用 CDATA，HTML 不必满足 XML 的闭合规则。窗口文档以 window 为根。创建时宿主读取 XML，由 LuaJIT 编译模板并展开节点树。生成的 HTML 缓存在 XML 旁，直接修改缓存会被覆盖。

## 表达式和控制流

```xml
<note>
  <template><![CDATA[
    <section@{attributes} title="?{hint}">
      <b if="?{title}">#{title}</b>
      {{ children() }}
    </section>
  ]]></template>
</note>
```

在窗口中写 `<note title="提示">今天<strong>已保存</strong>。</note>`。原生 HTML 和组件可以互相嵌套，业务文件遵守 XML 语法。模板输出的 HTML 不会再次编译。

- #{expr} 转义输出。{{ code }} 和 {% code %} 等价，均执行 Lua 语句，不自动输出返回值。用 {{ children() }} 按原顺序展开混排内容。
- ?{expr} 需独占整个属性值。false 和 nil 省略属性，if="?{expr}" 控制整个元素。0 和空字符串为真。
- @{attributes} 转发公共属性。内嵌 JS、CSS 和事件属性保留原文。

## 迁移至 1.0.0.16

请配套使用[同一版 SDK](https://github.com/cexer/zionjs/releases/tag/v1.0.0.16) 的 DLL 和 `zionjs/` 资源。旧模板见 [1.0.0.15 手册](https://github.com/cexer/zionjs/blob/v1.0.0.15/site/zh/templates.md)。C ABI 保持 1.0。

业务 XML 去掉 `zui-` 前缀。即使嵌在原生 HTML 中，旧标签也会报错。内部模板标识和 CSS 类名保留。button 改为 `pushbutton`，label 改为 `static`，check 改为 `checkbox`，input 改为 `editbox`，select 改为 `dropbox`，grid 改为 `gridbox`，menu 改为 `menubox`，confirm 改为 `messagebox`，image 改为 `imagebox`。多行只读文本使用 `<editbox multiline="true" readonly="true"/>`。

迁移 ZUT 时先把旧输出 `{{expr}}` 改为 `#{expr}`。现在双大括号内的函数调用会丢弃返回值。可选属性从 `${expr}` 改为 `?{expr}`，元素条件从 `if="#{expr}"` 改为 `if="?{expr}"`，通用属性引用从 `{{include zui-attributes}}` 改为 `@{attributes}`。不要批量改写 JS、CSS 和原生事件属性。

```html
{% for i = 1, 3 do %}
  <button title="?{hint}" disabled="?{locked=='true'}">#{i}</button>
{{ end }}
```

循环可以混用两种代码块，每一块自身的定界符须配对。属性表达式只求值一次。HTML 布尔属性在条件成立时仅输出属性名。XML 传入的是字符串，应显式比较 `"true"`。

## 混写 HTML 和组件

把第一例的 `note.zut` 放进窗口 XML 同级的 `components/`，再保存下面的窗口。文字和子元素按声明顺序输出。

```xml
<window buttons="close">
  <vlayout padding="12" spacing="8">
    <note title="Export" hint="Local files">Choose a <strong>format</strong>.</note>
    <dropbox height="28">
      <item value="png" selected="true">PNG</item>
      <item value="jpg">JPEG</item>
    </dropbox>
    <gridbox>
      <column title="File"/>
      <column title="Format"/>
      <row><cell>Atlas.png</cell><cell>PNG</cell></row>
    </gridbox>
  </vlayout>
</window>
```

`listbox` 下用一个 `item` 定义可重复的行模板。`dropbox` 接受 `item` 和原生 `option`。`menubox` 按顺序接收 `item` 和 `separator`。`tab` 放在 `tabstrip` 下，`row` 和 `column` 放在 `gridbox` 下，`cell` 放在 `row` 下。放错位置会在编译时报告错误。

## 覆盖原生标签

在窗口 XML 同目录的 `components/select.zut` 保存以下定义。此时 `<select>` 使用自定义模板，`<html:select>` 强制使用原生标签。模板内输出的 select 直接交给 WKE，不会递归。覆盖仅作用于加载这个目录的文档。字符串解析接口没有应用目录。

```xml
<select override="true">
  <template><![CDATA[
    <section><select@{attributes}>{{ children() }}</select></section>
  ]]></template>
</select>
```

## 选择布局

单行或单列使用 [横排](hlayout.html) 或 [竖排](vlayout.html)，省略尺寸的子项平分剩余空间。列数随宽度变化时使用 [平铺](tilelayout.html)，控件间有尺寸依赖时用 [VFL](autolayout.html)。内容变化后调用 ZuiLayout.refresh()。隐藏面板应在取得有效尺寸后再测量。

## 排查错误

创建窗口之前可用 zionjsParseTemplateFile("app/app.xml") 检查输出，这一步不加载 WKE。下一次解析前复制返回值。模板语法错误或文件名和根标签不符时查看 zionjsGetLastError()。
