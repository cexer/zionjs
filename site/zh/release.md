## 构建和测试

准备 Windows x64、VS 2022 的 C++ 桌面开发工具和 Python 3，确保 PATH 可找到 zmake。在仓库根目录执行。

```bat
build.bat r
python -B tests/smoke.py
python -B tools/package.py
```

打包会递增 DLL 文件版本，并解压到新位置验证 SDK。ABI 1.0 独立管理。SDK 包含 include、lib、bin/tests.exe 和示例资源。产品分发时，在 EXE 旁放六个运行库 DLL、zionjs 资源目录和自己的 app 目录，附上许可说明。排除生成的 HTML、日志和个人设置。

## 故障排查

- entry 相对 zionjs.dll 解析。缺 DLL 时 Windows 可能在进入 main 前就终止程序。
- zionjsGetCacheState 返回 written、hit 或 memory，分别表示写入、命中或只在内存生成。
- 用 zionjsSetLogOptions 传入级别、回调和 opaque。JS 可调用 ZionJS.log("warning", "Missing value")。分级为 DEBUG、INFO、WARNING、ERROR。示例日志按天追加在 bin/log 下。
- 只加载可信本地内容。再分发前核对 [WKE 许可](licenses/wke/NOTICE.txt) 和微软运行库条款。Windows 构建未启用 SwinX。
