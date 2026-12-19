"""Match each documented function with its actual public C declaration."""
from pathlib import Path
import re

folder = Path(__file__).parent
header = (folder.parent/'include/zionjs.h').read_text('utf8')
# Use the C declaration for functions with a C++ default argument.
signatures = {m[2]:m[1] for m in re.finditer(
    r'^ZIONJS_API (.+?__cdecl (zionjs\w+)\([^;]*\);)', header, re.M)}


def reference(zh, code, md):
    def t(en,cn): return cn if zh else en

    text = md(t(
        '# C API reference\n\n'
        'This is the complete reference for the ZionJS x64 C ABI. Start with [Host C integration](bridge.html) for a guided program; use this page for every type, ownership rule and exported function. All function signatures are extracted from [zionjs.h](include/zionjs.h), and `site/check.py` verifies that the documented function set equals the public exports (24 functions at ABI 1.0).',
        '# C 接口参考\n\n'
        '本页是 ZionJS x64 C ABI 的完整参考。第一次接入请先读 [C 宿主集成](bridge.html) 的逐步示例；查类型、所有权规则和全部导出函数时使用本页。全部函数原型直接从 [zionjs.h](include/zionjs.h) 提取，`site/check.py` 会校验文档函数集合与公开导出（ABI 1.0 共 24 个函数）完全一致。'))

    text += md(t(
        '## Quick facts\n\n'
        '| Topic | Rule |\n'
        '| --- | --- |\n'
        '| Platform and ABI | Windows x64, UTF-8 API, `ZIONJS_ABI_VERSION = 0x00010000` (major in high 16 bits, minor in low 16 bits). File version is separate. |\n'
        '| Threading | One STA UI thread creates/operates all windows and pumps the message loop. Only `zionjsQuitLoop`, `zionjsAlloc` and `zionjsFree` may be called from other threads. |\n'
        '| Strings | All paths, keys, language codes, JSON and event names are UTF-8. Returned strings are borrowed unless explicitly copied or produced by `zionjsPostToWeb`. |\n'
        '| Return conventions | Functions returning `int` return `1` for success and `0` for failure, except `zionjsRunWindow`/`zionjsRunLoop` which return `0` on normal exit and `-1` on error. |\n'
        '| Errors | Failure details are thread-local UTF-8 text from `zionjsGetLastError()`; read and copy immediately on failure. Success need not clear an old error. |\n'
        '| Memory | `zionjsAlloc` returns caller-owned uninitialized bytes freed once by `zionjsFree`. Never free borrowed strings, handles, callback returns or memory from another allocator; do not cross CRT boundaries. |\n'
        '| Trust | Only trusted local XML, ZUT, CSS, JS and images may be loaded. WKE is in-process and cannot sandbox untrusted pages. |',
        '## 关键事实\n\n'
        '| 项目 | 规则 |\n'
        '| --- | --- |\n'
        '| 平台与 ABI | Windows x64、UTF-8 接口，`ZIONJS_ABI_VERSION = 0x00010000`（高 16 位主版本、低 16 位次版本）；文件版本独立管理。 |\n'
        '| 线程 | 所有窗口在同一 STA UI 线程创建和操作，并由该线程派发消息循环。只有 `zionjsQuitLoop`、`zionjsAlloc`、`zionjsFree` 可在其他线程调用。 |\n'
        '| 字符串 | 路径、键名、语言代码、JSON 和事件名均为 UTF-8。返回值默认借用，只有显式复制或 `zionjsPostToWeb` 复制的数据可长期保留。 |\n'
        '| 返回约定 | 返回 `int` 的函数成功为 `1`、失败为 `0`；`zionjsRunWindow`/`zionjsRunLoop` 例外：正常结束返回 `0`，出错返回 `-1`。 |\n'
        '| 错误 | 失败信息为线程局部 UTF-8 文本，由 `zionjsGetLastError()` 读取，失败后应立即读取并复制；成功调用不保证清空旧错误。 |\n'
        '| 内存 | `zionjsAlloc` 返回调用方拥有的未初始化字节，用 `zionjsFree` 恰好释放一次；不要释放借用字符串、句柄、回调返回值或其他分配器的内存，也不要跨 CRT 释放。 |\n'
        '| 信任边界 | 只允许加载可信本地 XML、ZUT、CSS、JS 与图片；WKE 在进程内运行，不能隔离不可信页面。 |'))

    text += '<label for="api-filter">'+t('Search functions and types','查找函数和类型')+'</label> <input id="api-filter" type="search" placeholder="zionjsCreateWindow">'
    text += '<p id="api-empty" hidden>'+t('No matching function','没有匹配的函数')+'</p>'

    # Types, options and callbacks (not counted as functions by the API inventory).
    text+='<section class="api-group"><h2>'+t('Types, constants and callbacks','类型、常量与回调')+'</h2>'
    for name,en,cn in [
        ('ZionJSWindowOptions',
         'Creation options. Zero-initialize, set `size = sizeof(ZionJSWindowOptions)`, then fill only the fields you need. `entry` is relative to `zionjs.dll` unless `preview = 1` (then a trusted absolute path and no disk cache). `opaque` is passed unchanged to `onWebCall` and `onConsole`. `onWebCall` is required for `ZionJS.call`; `onConsole` is optional and independent of the process log sink.',
         '创建选项。先清零并把 `size` 设为 `sizeof(ZionJSWindowOptions)`，再填需要的字段。默认 `entry` 相对 `zionjs.dll`；`preview = 1` 时必须是可信绝对路径且不写磁盘缓存。`opaque` 原样传给 `onWebCall` 和 `onConsole`。`onWebCall` 是 `ZionJS.call` 所需；`onConsole` 可选，与进程日志接收器互不影响。'),
        ('ZionjsOnWebCall',
         'Synchronous page-to-host callback. `method` is the name passed to `ZionJS.call`, `args_json` is UTF-8 JSON, `window` identifies the calling window and `opaque` is the option value. Return UTF-8 JSON text (for example `"true"` or an object) or `NULL` for an unhandled method. The returned pointer is borrowed by the bridge until the next call; use a string literal or storage that remains valid.',
         '页面到宿主的同步回调。`method` 是 `ZionJS.call` 的名称，`args_json` 是 UTF-8 JSON，`window` 标识调用窗口，`opaque` 是创建选项中的值。返回 UTF-8 JSON 文本（如 `"true"` 或对象），未处理的方法返回 `NULL`。返回指针只借用至下次调用，请使用字符串字面量或保持有效的存储。'),
        ('ZionjsOnWebCall / ZionJSWindowHandler',
         '`ZionJSWindowHandler` is a compatible alias of `ZionjsOnWebCall`. Both use the `__cdecl` calling convention.',
         '`ZionJSWindowHandler` 是 `ZionjsOnWebCall` 的兼容别名，都使用 `__cdecl` 调用约定。'),
        ('ZionJSOnConsole',
         'Per-window JavaScript console callback. `source` is the console method or `console.method`, `level` is a `ZionJSLogLevel`, `line` is 0 when unknown, and `message` is borrowed UTF-8. Runs on the emitting thread; copy strings you retain.',
         '单窗口 JavaScript 控制台回调。`source` 是控制台方法名或 `console.method`，`level` 为 `ZionJSLogLevel`，未知行号为 0，`message` 为借用 UTF-8。在产生日志的线程执行，需要保留的字符串请复制。'),
        ('ZionJSLogOptions',
         'Process-wide logging options for `zionjsSetLogOptions`. Field `level` is the minimum severity (`ZionJSLogLevel`), `callback` is `ZionJSOnLog`, and `opaque` is your context pointer. The framework copies the option struct, not the context. Pass `NULL` to disable logging.',
         '`zionjsSetLogOptions` 使用的进程级日志选项。`level` 是最低级别（`ZionJSLogLevel`），`callback` 是 `ZionJSOnLog`，`opaque` 是宿主上下文指针。框架只复制选项结构，不复制上下文。传 `NULL` 可停用日志。'),
        ('ZionJSLogLevel',
         'Minimum log severity: `ZIONJS_LOG_DEBUG = 0`, `ZIONJS_LOG_INFO = 1`, `ZIONJS_LOG_WARNING = 2`, `ZIONJS_LOG_ERROR = 3`. `ZionJS.log` accepts the same names or numbers.',
         '最低日志级别：`ZIONJS_LOG_DEBUG = 0`、`ZIONJS_LOG_INFO = 1`、`ZIONJS_LOG_WARNING = 2`、`ZIONJS_LOG_ERROR = 3`。`ZionJS.log` 接受同名文本或数字。'),
        ('ZionJSOnLog',
         'Process-wide log callback invoked synchronously on the emitting thread. `level` is an int `ZionJSLogLevel`; `source`, `message` and `opaque` follow the log options contract. `source` and `message` are borrowed and valid only during the call; copy before returning if needed.',
         '进程级日志回调，在产生日志的线程同步执行。`level` 为 `ZionJSLogLevel` 整数；`source`、`message` 与 `opaque` 遵循日志选项约定。`source` 和 `message` 只在调用期间有效，需要时在返回前复制。'),
        ('ZionJSWindow / ZionJSWebView / ZionJSLuaState',
         'Opaque handles. `ZionJSWindow*` identifies one window document; `ZionJSWebView` is the borrowed WKE view; `ZionJSLuaState*` is the window LuaJIT state. Never close/destroy borrowed views or states, never call `lua_close` on the state, and stop using every handle after the window is released.',
         '不透明句柄。`ZionJSWindow*` 标识一个窗口文档；`ZionJSWebView` 是借用的 WKE 视图；`ZionJSLuaState*` 是窗口的 LuaJIT 状态。不要关闭/销毁借用视图或状态，不要对状态调用 `lua_close`，窗口释放后停止使用所有句柄。'),
        ('ZIONJS_ABI_VERSION',
         '`0x00010000u` for ABI 1.0. Compare it with `zionjsGetVersion()`: high 16 bits are the major version, low 16 bits the minor version. File version (`ZIONJS_FILE_VERSION_STRING`) and ABI version are independent.',
         'ABI 1.0 的值为 `0x00010000u`。与 `zionjsGetVersion()` 比较：高 16 位主版本、低 16 位次版本。文件版本（`ZIONJS_FILE_VERSION_STRING`）与 ABI 版本独立。')]:
        if name == 'ZionjsOnWebCall / ZionJSWindowHandler':
            text+=f'<article id="ZionJSWindowHandler"><h3><a href="#ZionJSWindowHandler">ZionJSWindowHandler</a></h3>'+md(t(en,cn))+'</article>'
            continue
        if name in ('ZionJSWindow / ZionJSWebView / ZionJSLuaState','ZIONJS_ABI_VERSION'):
            anchor='ZionJSHandles' if ' / ' in name else name
            decl='typedef struct ZionJSWindow ZionJSWindow;\ntypedef ... ZionJSWebView;\ntypedef ... ZionJSLuaState;' if anchor=='ZionJSHandles' else '#define ZIONJS_ABI_VERSION 0x00010000u'
            text+=f'<article id="{anchor}"><h3><a href="#{anchor}">{name}</a></h3>'+code(decl)+md(t(en,cn))+'</article>'
            continue
        pattern=(r'typedef (?:struct|enum) '+name+r' \{[^}]*\} '+name+r';'
                 if 'On' not in name else r'typedef [^;\n]+\(__cdecl \*'+name+r'\)\([^;]+\);')
        declaration=re.search(pattern,header)[0]
        declaration=re.sub(r'[ \t]*/\*.*?\*/','',declaration)
        text+=f'<article id="{name}"><h3><a href="#{name}">{name}</a></h3>'+code(declaration)+md(t(en,cn))+'</article>'

    field_rows=[
        ('ZionJSWindowOptions.size','`uint32_t`','Must equal `sizeof(ZionJSWindowOptions)`.','必须等于 `sizeof(ZionJSWindowOptions)`。'),
        ('ZionJSWindowOptions.entry','`const char*`','UTF-8 XML entry path relative to `zionjs.dll`, or absolute when `preview = 1`.','UTF-8 XML 入口，默认相对 `zionjs.dll`；`preview = 1` 时为绝对路径。'),
        ('ZionJSWindowOptions.onWebCall','`ZionjsOnWebCall`','Synchronous handler for `ZionJS.call`; return borrowed JSON or `NULL`.','`ZionJS.call` 的同步处理器，返回借用 JSON 或 `NULL`。'),
        ('ZionJSWindowOptions.opaque','`void*`','Passed unchanged to both callbacks.','原样传给两个回调。'),
        ('ZionJSWindowOptions.onConsole','`ZionJSOnConsole`','Optional per-window console receiver.','可选的单窗口控制台接收器。'),
        ('ZionJSWindowOptions.preview','`int32_t`','`1` = trusted absolute local XML path and no disk cache; `0` = normal mode.','`1` 表示可信绝对 XML 路径且不写磁盘缓存；`0` 为普通模式。'),
        ('ZionJSLogOptions.level','`int`','Minimum `ZionJSLogLevel` (0–3). Invalid values make `zionjsSetLogOptions` fail.','最低 `ZionJSLogLevel`（0–3）；非法值会使 `zionjsSetLogOptions` 失败。'),
        ('ZionJSLogOptions.callback','`ZionJSOnLog`','Synchronous process-wide sink.','进程级同步日志接收器。'),
        ('ZionJSLogOptions.opaque','`void*`','Host context pointer owned by the caller.','调用方拥有的宿主上下文指针。')]
    text+='<div class="spec"><table><thead><tr><th scope="col">'+t('Field / constant','字段或常量')+'</th><th scope="col">'+t('Type / value','类型或值')+'</th><th scope="col">'+t('Meaning','含义')+'</th></tr></thead><tbody>'
    for f,ty,en,cn in field_rows:
        text+='<tr><th scope="row"><code>'+f+'</code></th><td>'+md(ty).strip()[3:-4]+'</td><td>'+md(t(en,cn)).strip()[3:-4]+'</td></tr>'
    text+='</tbody></table></div>'

    text += md(t(
        '## Ownership and lifetime\n\n'
        '| Object | Who owns it | Valid until | Free / release |\n'
        '| --- | --- | --- | --- |\n'
        '| `ZionJSWindow*` | Runtime window registry; host uses borrowed handle | `zionjsRunWindow` returns normally, or `zionjsDestroyWindow` is called | Do not free; in shared loop call `zionjsDestroyWindow` once |\n'
        '| `onWebCall` return string | Host callback storage (bridge borrows it) | Next bridge call | Return a literal or valid buffer; never return allocated memory expecting runtime to free it |\n'
        '| `zionjsPostToWeb` event/JSON arguments | Runtime copies both strings | Caller may reuse buffers immediately | Nothing to free |\n'
        '| `zionjsGetLastError`, `zionjsGetTranslateTable/String`, `zionjsGetOSLanguage`, `zionjsParseTemplate*`, `zionjsGetCacheState` | Runtime/thread/parse buffer | Documented next call or window close; copy to retain | Nothing to free |\n'
        '| `zionjsGetHwnd/GetWebView/GetLuaState` | Window/document | Window lifetime; UI thread only | Never close/destroy viewed objects; no `lua_close` |\n'
        '| `zionjsAlloc` result | Caller | Caller decides | `zionjsFree` exactly once; `NULL` allowed |',
        '## 所有权与生命周期\n\n'
        '| 对象 | 所有者 | 有效期 | 释放方式 |\n'
        '| --- | --- | --- | --- |\n'
        '| `ZionJSWindow*` | 运行时窗口注册表，宿主只借用句柄 | `zionjsRunWindow` 正常返回或调用 `zionjsDestroyWindow` | 不要直接释放；共享循环模式调用一次 `zionjsDestroyWindow` |\n'
        '| `onWebCall` 返回串 | 宿主回调存储，桥只借用 | 下一次桥调用 | 返回字符串字面量或保持有效的缓冲；不要返回等待运行时释放的分配内存 |\n'
        '| `zionjsPostToWeb` 事件名/JSON 参数 | 运行时复制两份字符串 | 调用后即可复用缓冲 | 无需释放 |\n'
        '| `zionjsGetLastError`、`zionjsGetTranslateTable/String`、`zionjsGetOSLanguage`、`zionjsParseTemplate*`、`zionjsGetCacheState` | 运行时/线程/解析缓冲 | 下次调用或窗口关闭前，需要时复制 | 无需释放 |\n'
        '| `zionjsGetHwnd/GetWebView/GetLuaState` | 窗口/文档 | 窗口生命周期；仅 UI 线程 | 不要关闭或销毁视图/Lua 状态，不调用 `lua_close` |\n'
        '| `zionjsAlloc` 返回内存 | 调用方 | 调用方决定 | `zionjsFree` 恰好一次；允许 `NULL` |'))

    text += md(t(
        '## Function reference by task\n\n'
        'The groups below cover every exported function. `site/c_api.py` asserts that the documented function set equals the declarations found in `zionjs.h`.',
        '## 按任务分组的函数参考\n\n'
        '以下分组覆盖全部导出函数。`site/c_api.py` 会断言文档函数集合与 `zionjs.h` 中的声明完全一致。'))
    seen=set()
    for line in (folder/'c_api.txt').read_text('utf8').splitlines():
        if line.startswith('#'):
            if seen: text+='</section>'
            text+='<section class="api-group"><h2>'+t(*line[1:].split('|'))+'</h2>'
        else:
            suffix,en,cn=line.split('|')
            name='zionjs'+suffix
            assert name not in seen, name
            seen.add(name)
            text+=f'<article id="{name}"><h3><a href="#{name}">{name}</a></h3>'+code(signatures[name])+md(t(en,cn))+'</article>'
    assert seen==set(signatures), seen.symmetric_difference(signatures)
    return text+'</section>'
