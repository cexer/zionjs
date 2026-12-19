"""Bilingual reference tables shared by the component and JavaScript pages."""
from html import escape
from pathlib import Path
import re

base = Path(__file__).parent


def entries(name):
    for line in (base / (name + '.txt')).read_text('utf8').splitlines():
        if line.strip():
            yield line.split('|')


parameters = {key: (default, en, zh) for key, default, en, zh in entries('parameters')}
events = {key: (name, en, zh) for key, name, en, zh in entries('events')}
controls = {key: (attrs.split(), hooks.split()) for key, attrs, hooks in entries('controls')}
common = 'id name class width height tooltip inset minimum align share'.split()
direct = set('window column row cell menu menuitem menusep option attributes root tooltip titlebar tab confirm'.split())
links = dict.fromkeys('grid listbox column row cell listitem menu menuitem menusep'.split(), 'gridbox.rows')
links.update(dict.fromkeys('tab tabstrip tablayout'.split(), 'tabstrip.bind'))
links.update(dict.fromkeys('panel groupbox hlayout vlayout tilelayout autolayout'.split(), 'ZUI.layout'))
links.update(listbox='listbox.rows', listitem='listbox.rows', menu='menubox.close', slider='slider.value')
links.update(window='window.show', titlebar='window.sync', hsplitter='hsplitter.bind', vsplitter='vsplitter.bind', root='ZUI.resolve',
             input='ZUI.tie', select='dropbox.options', option='dropbox.options',
             confirm='$messagebox', tooltip='ZUI.translate', label='ZUI.translate')


def table(headers, rows):
    out = '<div class="spec"><table><thead><tr>'
    out += ''.join('<th scope="col">'+escape(x)+'</th>' for x in headers)
    out += '</tr></thead><tbody>'
    for name, *values in rows:
        out += '<tr><th scope="row"><code>'+escape(name)+'</code></th>'
        out += ''.join('<td>'+escape(x)+'</td>' for x in values)+'</tr>'
    return out+'</tbody></table></div>'


def component(key, zh):
    def t(en, cn):
        return cn if zh else en

    attrs, hooks = controls[key]
    def fields(keys):
        data = [(k.split('.')[-1], parameters[k][0], parameters[k][1+zh]) for k in keys]
        return table(t(['Attribute','Default / format','Behavior'],['属性','默认值或格式','作用']), data)

    result = '<h2 id="parameters">'+t('Parameters','参数')+'</h2>'
    if attrs:
        result += fields(attrs)
    elif key in direct:
        result += '<p>'+t('No XML attributes. Placement is determined by the parent.','无 XML 属性，由父组件决定位置。')+'</p>'
    else:
        result += '<p>'+t('Uses the common attributes below.','使用以下通用属性。')+'</p>'
    if key not in direct:
        shared = [k for k in common if k not in [x.split('.')[-1] for x in attrs]]
        result += '<details class="shared"><summary>'+t('Common attributes','通用属性')+' · '+', '.join(shared)+'</summary>'+fields(shared)+'</details>'
    result += '<h2 id="events">'+t('Events and callbacks','事件与回调')+'</h2>'
    result += table(t(['Event or callback','When it runs'],['事件或回调','触发时机与处理方式']),
                    [(events[k][0], events[k][1+zh]) for k in hooks])
    if key in links:
        result += '<p><a href="javascript.html#'+links[key]+'">'+links[key]+' ↗</a></p>'
    return result


plugins = [
    ('tie(value, changed)', 'jQuery', 'Sets each value and binds its changes. The callback receives a string.', '为每个控件设值并绑定变化，回调参数是字符串。', '$("#volume").tie(30, function (v) { ZionJS.log(v); });'),
    ('translate(translate?)', 'jQuery', 'Translates the descendants of each selected container.', '翻译每个匹配容器的后代节点。', '$("#settings").translate();'),
]


def reference(zh, code):
    def t(en, cn):
        return cn if zh else en

    sections = list(entries('javascript'))
    sections.append(('#jquery','jQuery plugins','jQuery 插件'))
    sections.extend([('$(selector).'+sig, result, en, cn, sample) for sig, result, en, cn, sample in plugins])
    body = '<p class="lead">'+t('Run view code inside ZionJS.ready. Each window has its own document and JavaScript objects.', '把界面初始化写在 ZionJS.ready 回调中。每个窗口都有自己的文档和 JavaScript 对象。')+'</p>'
    body += '<h2 id="runtime-model">'+t('Runtime model and lifecycle','运行时模型与生命周期')+'</h2>'
    body += '<p>'+t('Every window loads `ui.js`, the bundled jQuery and your application scripts. The page runtime installs the language pack, runs ready callbacks, mounts controls in document order, translates declared labels and performs the first layout. After that, all APIs below operate on that one document; opening another window creates fresh definitions, shared members and instances.', '每个窗口加载 `ui.js`、随附 jQuery 和业务脚本。页面运行时依次安装语言包、执行 ready 回调、按文档顺序挂载控件、翻译声明式标签并完成首次排版。之后所有 API 都操作当前这一份文档；新窗口会得到全新的定义、共享成员与实例。')+'</p>'
    body += '<ol>'+''.join('<li>'+x+'</li>' for x in t([
        '**Load** – `native.js`, jQuery, `i18n.js`, `ui.js`, layout and component scripts register globals and install modules.',
        '**DOMContentLoaded** – language table is installed; `ZionJS.ready(fn)` callbacks (queued or immediate) run before initial layout; `ZUI.mount(document, true)` mounts controls; `ZUI.translate` and `ZUI.layout` finish the first screen.',
        '**Interaction** – DOM events call component handlers; `ZUI.notify` bubbles a DOM event; `ZUI.on/emit` runs document hooks; `ZionJS.call` is synchronous to C; `ZionJS.on` receives queued host events.',
        '**Updates** – `ZUI.update(root, changes)` runs a component `update` hook; `ZUI.layout()` recomputes layout after structural changes.',
        '**Teardown** – `ZUI.unmount(root)` calls each instance `unmount` from child to parent without removing DOM; window close releases the whole document.'
    ], [
        '**加载** – `native.js`、jQuery、`i18n.js`、`ui.js`、布局与组件脚本注册全局对象并安装模块。',
        '**DOMContentLoaded** – 安装语言表；`ZionJS.ready(fn)` 回调（排队或立即）在首次排版前执行；`ZUI.mount(document, true)` 挂载控件；`ZUI.translate` 与 `ZUI.layout` 完成首屏。',
        '**交互** – DOM 事件调用组件处理器；`ZUI.notify` 派发冒泡 DOM 事件；`ZUI.on/emit` 运行文档级钩子；`ZionJS.call` 同步调用 C；`ZionJS.on` 接收宿主排队事件。',
        '**更新** – `ZUI.update(root, changes)` 调用组件 `update` 钩子；结构变化后调用 `ZUI.layout()` 重算布局。',
        '**销毁** – `ZUI.unmount(root)` 从子到父调用各实例 `unmount`，不移除 DOM；窗口关闭时释放整份文档。'
    ]))+'</ol>'
    body += '<ul>' + ''.join('<li><code>'+a+'</code> — '+b+'</li>' for a,b in [
        ('ZUI / ZionJS.ui',t('Framework namespace for this document. Control APIs accept one DOM node or a single-element jQuery collection.','当前文档的框架命名空间。控件 API 接受单个 DOM 节点或只含一个元素的 jQuery 选择集。')),
        ('ZI18N / ZionJS.i18n',t('Language namespace. `ZI18N.get` asks the host; `ZI18N.text`/`ZT` reads the local cache.','语言命名空间。`ZI18N.get` 查询宿主，`ZI18N.text`/`ZT` 读取本地缓存。')),
        ('ZionJS',t('Host bridge and page bootstrap: `ready`, `call`, `on`, `log` and aliases `ui`/`i18n`.','宿主桥接与页面启动：`ready`、`call`、`on`、`log`，以及 `ui`/`i18n` 别名。')),
        ('window',t('Current native window controller: `sync`, `icon`, `resize`, `move`, `show`, `hide`, `ontop`.','当前原生窗口控制器：`sync`、`icon`、`resize`、`move`、`show`、`hide`、`ontop`。')),
        ('$',t('Bundled jQuery 3.7.1. Single-element selections expose component names as properties, for example `$("#a").counter`.','随附 jQuery 3.7.1。单元素选择集可用属性访问组件，例如 `$("#a").counter`。')),
        ('$component / component',t('Instance accessors registered by `ZUI.component`: `$name(selectorOrNode)` and `$(selector).name` return the same public API.','`ZUI.component` 注册的实例访问器：`$name(selectorOrNode)` 与 `$(selector).name` 返回同一公开接口。')),
        ('?',t('An optional argument in signatures. Omit the question mark in code.','签名中的可选参数，实际调用时不写问号。'))]) + '</ul>'
    body += '<ul>' + ''.join('<li><strong>'+a+'：</strong>'+b+'</li>' for a,b in [
        (t('Synchronous vs queued','同步与排队'),t('`ZionJS.call` and `ZUI.notify`/`ZUI.on`/`ZUI.emit` complete before returning. `window` move/resize/show requests and `zionjsPostToWeb` events are queued; `true`/`1` means accepted or queued, not completed.','`ZionJS.call` 与 `ZUI.notify`/`ZUI.on`/`ZUI.emit` 在返回前同步完成；`window` 的移动/缩放/显隐请求和 `zionjsPostToWeb` 事件进入队列，`true`/`1` 只表示已接受或已入队。')),
        (t('Events','事件'),t('DOM/component events use jQuery `.on()` and receive an Event (`event.originalEvent.detail` for `ZUI.notify`). Host events use `ZionJS.on(name, fn)` and receive already-parsed JSON (one listener per name per document).','DOM/组件事件用 jQuery `.on()` 监听，收到 Event（`ZUI.notify` 的负载在 `event.originalEvent.detail`）。宿主事件用 `ZionJS.on(name, fn)` 监听并接收已解析 JSON（每文档同名一个监听器）。')),
        (t('Errors','错误'),t('Invalid arguments, unknown fragments, missing components and binding errors throw `Error`. A binding error includes the control/attribute; `ZUI.resolve` rethrows with name and expression. Page errors are reported to `window.__zionjsError` and the host log.','非法参数、未知片段、未挂载组件和绑定错误会抛出 `Error`；绑定错误包含控件与属性，`ZUI.resolve` 会附带名称和表达式重新抛出。页面错误记录到 `window.__zionjsError` 与宿主日志。')),
        (t('Ownership','所有权'),t('Component state lives in the mount closure; shared module members live on `ZUI.<name>` for the document lifetime. Call `ZUI.unmount` before removing a subtree and remove your own jQuery listeners.','组件状态在 mount 闭包；共享模块成员属于 `ZUI.<name>`，生命周期到文档关闭。移除子树前调用 `ZUI.unmount`，并自行解绑业务 jQuery 监听器。'))]) + '</ul>'
    body += '<p>'+t('Coverage: this reference lists every runtime method, component instance method, controller method and jQuery plugin. Component XML parameters, events, examples and template/CSS source are on each [Component reference](window.html) page; host C functions are in the [C API reference](api.html).', '覆盖范围：本页列出全部运行时方法、组件实例方法、控制器方法与 jQuery 插件。组件的 XML 参数、事件、示例与模板/CSS 源码在各自[组件参考](window.html)页；宿主 C 函数在 [C 接口参考](api.html)。')+'</p>'
    body = re.sub(r'`([^`]+)`', r'<code>\1</code>', body)
    body = re.sub(r'\*\*(.+?)\*\*', r'<strong>\1</strong>', body)
    body += '<p class="jump">'+''.join('<a href="#group-'+r[0][1:]+'">'+r[1+zh]+'</a>' for r in sections if r[0].startswith('#'))+'</p>'
    body += '<input type="search" id="api-filter" placeholder="'+t('Search functions, parameters or examples','查找方法、参数或示例')+'"><p id="api-empty" hidden>'+t('No results','没有匹配项')+'</p>'
    for row in sections:
        if row[0].startswith('#'):
            if row != sections[0]:
                body += '</section>'
            group = row[0][1:]
            body += '<section class="api-group" id="group-'+group+'"><h2>'+row[1+zh]+'</h2>'
            if group == 'window':
                body += '<p>'+t('Move, resize, show, hide and topmost requests run on the host queue. A true result means accepted. Read dimensions after resize.', '移动、尺寸、显隐与置顶通过宿主消息队列执行。返回 true 表示接受请求，实际尺寸在 resize 事件后读取。')+'</p>'
            if group == 'shared':
                body += '<p>'+t('Shared members exist once per document when their module loads. Component authors own these fields. Use $gridbox("#files") for one mounted instance.','组件脚本加载后，每份文档有一组共享成员。共享字段由对应组件维护。操作指定实例请用 $gridbox("#files")。')+'</p>'
            if group == 'jquery':
                body += '<p>'+t('Two ways to use one mounted component. Only registered components have these accessors. Window methods stay on window.', '两种入口访问同一个已挂载实例。只有已注册的组件提供这些入口。窗口操作直接使用 window。')+'</p>'
                body += '<pre><code>'+escape('$gridbox("#files").rows(records);\n$("#files").gridbox.fit();\n$gridbox("#files").dom.addClass("loaded");\n$slider("#volume").value(50);')+'</code></pre>'
                body += '<p>'+t('Collection methods return the same selection.','集合方法返回原选择集。')+'</p>'
            continue
        sig, result, en, cn, sample = row
        name = sig.replace('$(selector).','jquery.').split('(')[0]
        body += f'<article id="{name}"><h3><a href="#{name}">{escape(sig)}</a></h3>'
        body += '<p>'+escape(t(en,cn))+'</p><p>'+t('Returns ','返回值 ')+'<code>'+escape(result)+'</code></p>'
        if name in ('gridbox.rows','tabstrip.bind'):
            body += '<ul>'+''.join('<li><code>'+escape(k)+'</code> — '+escape(t(e,c))+'</li>' for owner,k,e,c in entries('options') if owner==name)+'</ul>'
        if group == 'jquery':
            target = name.replace('jquery.', 'ZUI.')
            body += f'<a href="#{target}">{target} ↗</a>'
        body += code(sample)+'</article>'
    return body+'</section>'
