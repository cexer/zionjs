"""Bilingual reference tables shared by the component and JavaScript pages."""
from html import escape
from pathlib import Path

base = Path(__file__).parent


def entries(name):
    for line in (base / (name + '.txt')).read_text('utf8').splitlines():
        if line.strip():
            yield line.split('|')


parameters = {key: (default, en, zh) for key, default, en, zh in entries('parameters')}
events = {key: (name, en, zh) for key, name, en, zh in entries('events')}
controls = {key: (attrs.split(), hooks.split()) for key, attrs, hooks in entries('controls')}
common = 'id name class width height tooltip inset minimum align share'.split()
direct = set('window column row cell menu menuitem menusep option attributes tooltip titlebar tab confirm'.split())
links = dict.fromkeys('grid listbox column row cell listitem menu menuitem menusep'.split(), 'ZUI.rows')
links.update(dict.fromkeys('tab tabstrip tablayout'.split(), 'ZUI.tabStrip'))
links.update(dict.fromkeys('panel groupbox hlayout vlayout tilelayout autolayout'.split(), 'ZUI.layout'))
links.update(window='window.show', titlebar='window.sync', splitter='ZUI.splitter',
             input='ZUI.tie', slider='ZUI.tie', select='ZUI.options', option='ZUI.options',
             confirm='ZUI.messageBox', tooltip='ZUI.translate', label='ZUI.translate')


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
    ('rows(records, options?)', 'jQuery', 'Rebuilds each selected grid or list from the same records.', '用同一组记录填充选中的表格或列表。', '$("#files").rows([{name:"Atlas"}]).addClass("loaded");'),
    ('options(items, value, change?)', 'jQuery', 'Replaces choices on each selected dropbox.', '替换每个下拉框的选项并指定当前值。', '$("#format").options(["PNG","JPEG"], "PNG");'),
    ('translate(translate?)', 'jQuery', 'Translates the descendants of each selected container.', '翻译每个匹配容器的后代节点。', '$("#settings").translate();'),
    ('splitter(left, initial, save)', 'function', 'Binds one handle to one pane. Store the returned release function.', '绑定单个分隔条和面板，保存返回的清理函数。', 'var release = $("#bar").splitter($("#left"), 160, saveWidth);'),
    ('tabStrip(host, translate?, request?, options?)', 'ZionJSTabStrip', 'Creates one tab controller with a separate content host.', '把页签栏与内容区配对，返回一个页签控制器。', 'var tabs = $("#tabs").tabStrip($("#page"));'),
    ('messageBox(text?, callback?)', 'ZionJSMessageBox', 'Select one messagebox. Omit arguments for its controller, or pass text and a callback to show it. The callback receives the button command.', '选择一个 messagebox。无参取得控制器，传正文和回调立即显示。回调收到按钮 command。', '$("#ask").messageBox("Save?", function (cmd) { ZionJS.log(cmd); });')
]


def reference(zh, code):
    def t(en, cn):
        return cn if zh else en

    sections = list(entries('javascript'))
    sections.append(('#jquery','jQuery plugins','jQuery 插件'))
    sections.extend([('$(selector).'+sig, result, en, cn, sample) for sig, result, en, cn, sample in plugins])
    body = '<p class="lead">'+t('Run view code inside ZionJS.ready. Each window has its own document and JavaScript objects.', '把界面初始化写在 ZionJS.ready 回调中。每个窗口都有自己的文档和 JavaScript 对象。')+'</p>'
    body += table(t(['Name','Meaning'],['名称','含义']),[
        ('ZUI',t('Alias of ZionJS.ui. Accepts one DOM node or a jQuery collection of one.','指向 ZionJS.ui。控件参数接受单个 DOM 节点或只匹配一个元素的 jQuery 对象。')),
        ('ZI18N',t('Alias of ZionJS.i18n. Use ZT for local text.','指向 ZionJS.i18n。用 ZT 快速读取本地译文。')),
        ('$',t('Bundled jQuery 3.7.1. The seven plugins below extend $.fn.','随附 jQuery 3.7.1。下方七个插件扩展 $.fn。')),
        ('?',t('An optional argument in signatures. Omit the question mark in code.','签名中表示可选参数，实际调用时不写问号。'))])
    body += '<p>'+t('Inside a window, use jQuery on for DOM events such as click. Register host messages with ZionJS.on. A component callback such as command receives the record that triggered the action.', '窗口内的 click 等 DOM 事件用 jQuery 的 .on() 监听。宿主投递的消息用 ZionJS.on() 接收。组件回调由使用组件时传入，例如 command 会收到触发操作的记录。')+'</p>'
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
            if group == 'jquery':
                body += '<p>'+t('Collection methods return the same selection. Controllers and splitters require exactly one match.','集合方法返回原选择集。控制器与分隔条要求恰好匹配一个元素。')+'</p>'
            continue
        sig, result, en, cn, sample = row
        name = sig.replace('$(selector).','jquery.').split('(')[0]
        body += f'<article id="{name}"><h3><a href="#{name}">{escape(sig)}</a></h3>'
        body += '<p>'+escape(t(en,cn))+'</p><p>'+t('Returns ','返回值 ')+'<code>'+escape(result)+'</code></p>'
        if name in ('ZUI.rows','ZUI.tabStrip'):
            body += table(t(['Option','Description'],['选项','说明']),[(k,t(e,c)) for owner,k,e,c in entries('options') if owner==name])
        if group == 'jquery':
            target = name.replace('jquery.', 'ZUI.')
            body += f'<a href="#{target}">{target} ↗</a>'
        body += code(sample)+'</article>'
    return body+'</section>'
