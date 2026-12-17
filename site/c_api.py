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
        'Look up a function here or follow [C API and events](bridge.html) to build a complete program. All signatures come from [zionjs.h](include/zionjs.h).',
        '本页按任务列出完整函数原型。第一次接入请先看 [C 接口与事件](bridge.html)。原型从 [zionjs.h](include/zionjs.h) 提取。'))
    text += md(t(
        'Use one STA thread for all windows. Commands returning int report success as 1 and failure as 0 except for the two run functions. Read `zionjsGetLastError()` immediately on failure.',
        '所有窗口在同一个 STA 线程上创建和操作。除两个运行循环函数外，返回 int 的命令成功为 1，失败为 0。失败后立即调用 `zionjsGetLastError()`。'))
    text += md(t(
        'Strings and handles are borrowed. Copy UTF-8 strings you need to retain. Stop using a window’s handles when it closes. Use `zionjsFree` only for allocations from `zionjsAlloc`.',
        '函数返回的字符串和句柄由框架管理。需要长期使用的 UTF-8 字符串请自行复制。窗口关闭后停止使用其句柄。只用 `zionjsFree` 释放 `zionjsAlloc` 分配的内存。'))
    text += '<label for="api-filter">'+t('Search functions and types','查找函数和类型')+'</label> <input id="api-filter" type="search" placeholder="zionjsCreateWindow">'
    text += '<p id="api-empty" hidden>'+t('No matching function','没有匹配的函数')+'</p>'
    text+='<section class="api-group"><h2>'+t('Options and callbacks','选项和回调')+'</h2>'
    for name,en,cn in [
        ('ZionJSWindowOptions','Set size to sizeof(ZionJSWindowOptions). Use preview = 1 for an absolute local file and no disk cache. Both callbacks receive opaque unchanged.',
         'size 填 sizeof(ZionJSWindowOptions)。preview 为 1 时，entry 使用本地绝对路径，不写磁盘缓存。两个回调均收到原样传入的 opaque。'),
        ('ZionjsOnWebCall','Handles a synchronous ZionJS.call. Return UTF-8 JSON stored until the next call, or NULL for an unhandled method.',
         '同步处理 ZionJS.call。返回的 UTF-8 JSON 字符串要保留到下次调用，未处理的方法返回 NULL。'),
        ('ZionJSOnConsole','Receives console output for one window. source names the console method. A zero line means unknown.',
         '接收单个窗口的控制台消息。source 表示控制台方法名，行号为 0 表示未知。'),
        ('ZionJSLogOptions','Install with zionjsSetLogOptions. The host owns the opaque context.',
         '通过 zionjsSetLogOptions 注册。opaque 指向的对象由宿主管理。'),
        ('ZionJSLogLevel','Choose the lowest severity to deliver to the process logger.',
         '指定传给进程日志回调的最低级别。'),
        ('ZionJSOnLog','Runs synchronously on the emitting thread. Copy source and message before returning if needed.',
         '在产生日志的线程同步执行。如需保留 source 和 message，在回调返回前复制。')]:
        pattern=(r'typedef (?:struct|enum) '+name+r' \{[^}]*\} '+name+r';'
                 if 'On' not in name else r'typedef [^;\n]+\(__cdecl \*'+name+r'\)\([^;]+\);')
        declaration=re.search(pattern,header)[0]
        declaration=re.sub(r'[ \t]*/\*.*?\*/','',declaration)
        text+=f'<article id="{name}"><h3><a href="#{name}">{name}</a></h3>'+code(declaration)+md(t(en,cn))+'</article>'
    text+='</section>'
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
