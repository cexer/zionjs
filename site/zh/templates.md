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

在窗口中写 <note title="提示">今天<strong>已保存</strong>。</note>。原生 HTML 和组件可以互相嵌套，业务文件遵守 XML 语法。模板输出的 HTML 不会再次编译。

- #{expr} 转义输出。{{ code }} 和 {% code %} 等价，均执行 Lua 语句，不自动输出返回值。用 {{ children() }} 按原顺序展开混排内容。
- ?{expr} 需独占整个属性值。false 和 nil 省略属性，if="?{expr}" 控制整个元素。0 和空字符串为真。
- @{attributes} 转发公共属性。内嵌 JS、CSS 和事件属性保留原文。

可信 XML 文件旁可放置应用自己的 components/ 目录。覆盖原生标签需在模板定义中写 override="true"。用 html:select 绕过覆盖。item、separator、column、row、cell、tab 由直接父组件解释。


## 选择布局

单行或单列使用 [横排](hlayout.html) 或 [竖排](vlayout.html)，省略尺寸的子项平分剩余空间。列数随宽度变化时使用 [平铺](tilelayout.html)，控件间有尺寸依赖时用 [VFL](autolayout.html)。内容变化后调用 ZuiLayout.refresh()。隐藏面板应在取得有效尺寸后再测量。

## 排查错误

创建窗口之前可用 zionjsParseTemplateFile("app/app.xml") 检查输出，这一步不加载 WKE。下一次解析前复制返回值。模板语法错误或文件名和根标签不符时查看 zionjsGetLastError()。
