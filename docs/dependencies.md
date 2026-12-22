# 依赖和来源

- [jQuery 3.7.1](https://code.jquery.com/jquery-3.7.1.min.js) 随窗口从本地加载。文件位于 bin/zionjs/jquery.js，参见 [MIT 许可](../licenses/jquery.LICENSE.txt)。
- [WKE](https://github.com/cexer/wke) 1.3.1.5 x64 来自 [cexer/wke v1.3.1.5](https://github.com/cexer/wke/tree/v1.3.1.5)。该移植保留 cexer 的视图、JS 绑定和加载回调，离线使用另一份 WebKit 移植工具、源代码适配和第三方依赖。SDK 配套提供 include/wke.h、lib/wke.lib 和 bin/wke.dll，必须同步更新。旧 wkeInit、jsArg 等接口与这一版不兼容。DLL 未签名，只加载可信本地界面。公开再分发前仍需核对对应源码、第三方声明及分发要求。
- LuaJIT v2.1 版本和源码归档见 3rdparty/LuaJIT，[MIT 许可](../licenses/luajit.LICENSE.txt)，使用上游 msvcbuild 的动态模式及 LUAJIT_ENABLE_CHECKHOOK。lua51.lib 是导入库。
- 从 ZTrayIt 沿用 cJSON 1.7.8 作为 DLL 内部 JSON 实现，未导出 cJSON 符号。MIT 许可见 [cJSON](../licenses/cjson.LICENSE.txt)。
- pugixml 静态编入 zionjs.dll，许可见 [pugixml](../licenses/pugixml.LICENSE.txt)。
- @lume/autolayout 0.10.2 和 @lume/kiwi 0.4.4 的本地脚本位于 bin/zionjs/autolayout，许可见 [autolayout](../licenses/autolayout.LICENSE.txt) 和 [kiwi](../licenses/kiwi.LICENSE.txt)。
- MSVCP140、VCRUNTIME140、VCRUNTIME140_1 是 WKE / LuaJIT 的运行依赖，沿用本机原运行库版本，公开发布前请核对 Visual C++ Redistributable 分发条件。

[WKE 原始声明](../licenses/wke/wke.LICENSE.txt) 来自 wke/wke.h，未指定 LGPL 版本。[SwinX](https://gitee.com/setoutsoft/swinx/blob/3b4d72c3358f253e90bac79339b4889a928e4d23/license_CN.txt) 非商用免费，商用收费。当前 Windows 构建在 WKE 的 CMakeLists.txt 中关闭 SwinX。请勿将 SwinX 的许可误作 WKE 的许可。
