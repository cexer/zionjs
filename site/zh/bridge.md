## 窗口归属

将 ZionJSWindowOptions 清零，填写 size、entry、onWebCall 和 opaque。所有窗口在同一个 STA 线程创建。zionjsRunWindow 显示一个窗口并泵送消息直到关闭，循环负责释放关闭的窗口。多窗口先逐个调用 zionjsShowWindow，再调用 zionjsRunLoop。用 zionjsQuitLoop 主动停止共用循环，仍打开的窗口会保留。请求关闭用 zionjsCloseWindow，仅对存活句柄调用 zionjsDestroyWindow。

## 两个通信方向

```js
ZionJS.ready(function () {
    ZionJS.on("progress", function (data) {
        document.getElementById("status").textContent = data.percent + "%";
    });
    ZionJS.call("start", {job: 7});
});
```

调用会同步进入 onWebCall。检查方法名及 JSON 参数，返回借用的 UTF-8 JSON 字符串，保证回调返回后仍可读取。未处理的命令返回 NULL。耗时工作移到后台，完成后回到 UI 线程投递结果。

```c
zionjsPostToWeb(window, "progress", "{\"percent\":50}");
```

投递时会复制两个字符串。返回成功只表示进入队列，不会触发 onWebCall。同一事件名保留一个监听函数，发起工作前先注册监听。

## 生命周期与诊断

zionjsGetHwnd、zionjsGetWebView 和 zionjsGetLuaState 返回的句柄归窗口所有，不要自行关闭，窗口销毁后失效。共享内存使用 zionjsAlloc 和 zionjsFree 配对。回调签名见 [C 头文件](include/zionjs.h)，外部消息循环见 [ZTrayIt 的宿主](https://github.com/cexer/ztrayit/blob/master/src/ui/zion_host.cpp)。
