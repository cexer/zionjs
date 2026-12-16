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
