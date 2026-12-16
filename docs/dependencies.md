# 依赖和来源

- ZUI、LuaJIT 模板编译器及 WKE 宿主从本机 ZTrayIt 的 wke 分支提交 73e78b9d099e55eaac339e2a7c5274ba516a1e00 独立提取。去掉了业务、托盘、配置、WebView2 和项目特有测试接口。构建、运行均不需要原仓库。
- [WKE](https://github.com/cexer/wke) x64 的 include/wke.h、lib/wke.lib 与 bin/wke.dll 来自同一份 WKE 构建。SDK 头文件为 C 编译增加了 C++ 虚函数和 wchar_t 声明保护，导出 ABI 保持不变，wke.h 标明 LGPL。原始 DLL 未签名。演示仅面向可信本地 UI。公开再分发前需核对对应 WKE 源码、WebKit 第三方声明和分发条款。
- LuaJIT v2.1 版本和源码归档见 3rdparty/LuaJIT，[MIT 许可](../licenses/luajit.LICENSE.txt)，使用上游 msvcbuild 的动态模式及 LUAJIT_ENABLE_CHECKHOOK。lua51.lib 是导入库。
- 从 ZTrayIt 沿用 cJSON 1.7.8 作为 DLL 内部 JSON 实现，未导出 cJSON 符号。MIT 许可见 [cJSON](../licenses/cjson.LICENSE.txt)。
- pugixml 静态编入 zionjs.dll，许可见 [pugixml](../licenses/pugixml.LICENSE.txt)。
- @lume/autolayout 0.10.2 和 @lume/kiwi 0.4.4 的本地脚本位于 bin/zionjs/autolayout，许可见 [autolayout](../licenses/autolayout.LICENSE.txt) 和 [kiwi](../licenses/kiwi.LICENSE.txt)。
- MSVCP140、VCRUNTIME140、VCRUNTIME140_1 是 WKE / LuaJIT 的运行依赖，沿用本机原运行库版本，公开发布前请核对 Visual C++ Redistributable 分发条件。

[WKE 原始声明](../licenses/wke/wke.LICENSE.txt) 来自 wke/wke.h，未指定 LGPL 版本。[SwinX](https://gitee.com/setoutsoft/swinx/blob/3b4d72c3358f253e90bac79339b4889a928e4d23/license_CN.txt) 非商用免费，商用收费。当前 Windows 构建在 WKE 的 CMakeLists.txt 中关闭 SwinX。请勿将 SwinX 的许可误作 WKE 的许可。
