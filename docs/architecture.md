# ZionJS 的对象和依赖

原生实现位于 src 下。源码文件使用小写单词和下划线，类使用大驼峰。宿主只依赖 include/zionjs.h 中的 C ABI。公开的 ZionJSWindow 在 C 中是不透明句柄，C++ 实现在 window.h / window.cpp。

| 文件 | 职责 |
| --- | --- |
| api.cpp | C ABI 参数检查、异常边界、借用结果及内存分配 |
| runtime.h / runtime.cpp | ZionJSRuntime 管理 UI 线程、窗口所有权、共享消息循环、跨线程退出和语言变更分发 |
| window.h / window.cpp | ZionJSWindow 管理单个窗口的生命周期、消息队列入口、JS 回调、本窗口的 COM 及资源释放顺序 |
| document.h / document.cpp | ZionJSDocument 管理 XML 窗口配置和 HTML 资源内联，持有该文档的模板实例 |
| template.h / template.cpp | ZionJSTemplate 持有 LuaJIT 状态、组件源快照、模板引擎与缓存状态，负责渲染和完整性校验 |
| wke_host.h / wke_host.cpp | ZionJSWkeHost 封装 Win32、WKE 视图、绘制、输入、窗口消息和桥接身份检查 |
| base/resources.h / resources.cpp | 解析相对 DLL 的路径，限制本地资源范围及读取长度，校验 UTF-8 |
| base/log.h、base/log.cpp 和 base/error.h | ZionJSLogger 过滤并同步分发日志，ZionJSError 保存异常来源及行号 |
| base/json.h | 以 ZJsonOwned 管理 cJSON 对象及输出字节的所有权 |
| i18n/lang_service.h / lang_service.cpp | ZLangService 管理常驻词表、当前语言、预先序列化的整表 JSON 及变更通知 |
| i18n/translate.h / translate.cpp | 翻译桥接协议及语言事件序列化 |

运行时只在 UI 线程管理活动窗口。窗口在加载前登记，确保首帧 JS 查询拿到正确句柄。循环中的销毁请求在消息处理退栈后统一回收，先销毁 WKE 视图及 HWND，再释放文档的 Lua 状态，最后退出 COM。独立模板解析只创建临时模板实例，不加载 WKE。

语言服务沿用 ZTrayIt 的 XML 词表、先构建后替换及变更通知机制，保留多语言快照。其自身不持有 HWND，也不调用 JS。运行时将变更广播到当前窗口，JS 在本地重新应用翻译。详见 [API](api.md)。

## XML 与 ZUT 编译

文件入口依次读取 `zionjs/components/` 和 XML 同级的 `components/`，在当前文档内编译模板。组件目录允许根级 ZUT 和一级子目录，组件脚本与样式相对各自的 ZUT 解析。组件依赖由 for、src 与可选的 theme 显式指定。宿主按文档记录主题样式路径，在实际切换时加载匹配的 CSS。字符串入口仅读取框架目录。ZUT 由 template.cpp 扫描 zui 直属的 template 与 script 正文，自动包裹 CDATA，遇到 ]]> 时分段，缓存指纹使用原文件。普通应用 XML 不做这一步。pugixml 保留文字、CDATA 和元素的先后次序，Lua 按直接父组件解析局部标签，在过滤子节点前校验位置。业务 XML 使用无前缀标签。

`#{expr}` 对结果做 HTML 转义，`?{expr}` 决定输出属性，`if="?{expr}"` 决定是否输出整个子树，`@{name}` 按名称引用模板。`{{ code }}` 和 `{% code %}` 使用同一个 Lua 执行环境。模板生成的内容不进行二次求值。XML、模板定义或编译器内容发生变化时，缓存会自动失效。

## 绘制调度

WKE 1.2.1.5 首次标脏时用 wkeOnRepaintRequested 通知窗口。此回调仅调用 InvalidateRect，交给 Windows 合并重绘。WM_PAINT 中先调用 wkeRepaintIfNeeded，普通窗口从 WKE 持有的 DC 用 BitBlt 复制无效区域。XP 圆角窗口用 UpdateLayeredWindow 提交整张带 Alpha 的位图。绘制开始时清走本帧已取出的区域，绘制过程中产生的下一帧失效仍保留。宿主不要替换此回调。

原生事件入队后按窗口合并唤醒，在同步调用退出后派发。启动期间由 16 ms 计时器检测就绪，之后改为 250 ms 的状态和异常检查。WebKit 的短定时器唤醒 UI 线程处理脚本，后台回调不直接进入 JS 或绘制。宿主可继续使用自己的 Win32 消息循环，仍需派发整条线程上的消息，包括隐藏计时器窗口。

## 每个窗口的 JavaScript 运行时

`bin/zionjs/ui.js` 在每份文档内执行一次。`ZUI` 是应用可用的框架入口。`ZUI.install(fn)` 立即调用模块函数并传入本页的 `ZUI`。所有模块共享同一对象，新文档重新创建。运行时私有管理注册表、页面事件和模板节点。注册组件后，组件名下可定义本页共享的方法和状态，例如 `ZUI.gridbox.cancelDrag` 和 `ZUI.gridbox.dragOwner`。列宽、滑块值等实例数据由各实例维护。

组件脚本调用 `ZUI.component(name, definition)` 登记生命周期。`ZUI.mount` 从根节点标记找到定义，为每个新根创建独立上下文，保存 `mount(dom)` 返回的公开对象。`$gridbox("#files")` 和 `$("#files").gridbox` 查找同一份接口，`.dom` 指回根的 jQuery 对象。详细过程见[定义组件与运行时](../site/zh/components.md)。
