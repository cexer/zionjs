## 从声明到 DOM

在 zionjs/components 下放 counter.zut，根标签为 zui-counter。每个文件定义一个组件。内部 template 使用 CDATA，HTML 不必满足 XML 的闭合规则。窗口文档以 zui-window 为根。创建时宿主读取 XML，由 LuaJIT 编译模板并展开节点树。生成的 HTML 缓存在 XML 旁，直接修改缓存会被覆盖。

## 表达式和控制流

```xml
<zui-note>
  <template><![CDATA[
    <section{{include zui-attributes}}>
      <b if="#{title}">{{title}}</b>
      <span title="${hint}">{{text()}}</span>
      {{children()}}
    </section>
  ]]></template>
</zui-note>
```

窗口中写 `<zui-note title="提示">保存成功</zui-note>`。双大括号转义 HTML 文本。完整属性表达式返回 false 或 nil 时省略整个属性，元素条件不成立时跳过整棵子树。Lua 中数字零和空字符串都为真。XML 传入字符串，布尔标志需要显式比较。带连字符的属性用 `this["row-gap"]` 读取。不要将业务数据拼入脚本。

## 选择布局

单行或单列使用 [横排](hlayout.html) 或 [竖排](vlayout.html)，省略尺寸的子项平分剩余空间。列数随宽度变化时使用 [平铺](tilelayout.html)，控件间有尺寸依赖时用 [VFL](autolayout.html)。内容变化后调用 ZuiLayout.refresh()。隐藏面板应在取得有效尺寸后再测量。

## 排查错误

创建窗口之前可用 zionjsParseTemplateFile("app/app.xml") 检查输出，这一步不加载 WKE。下一次解析前复制返回值。模板语法错误或文件名和根标签不符时查看 zionjsGetLastError()。
