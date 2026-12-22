"""Generate a static bilingual manual. No network requests or external packages."""
from pathlib import Path
from html import escape as esc
import re, shutil
import sys
from gallery import screenshot, overview, counter_shot
from c_api import reference
import js_reference
base = Path(__file__).resolve().parent
root = base.parent
sys.path.insert(0, str(root / 'tools'))
from zut_source import read_zut
out = root/'build/pages'
out.mkdir(exist_ok=True,parents=True)
(out/'.nojekyll').touch()
shutil.copyfile(base/'site.css',out/'site.css')
shutil.copyfile(base/'manual.js',out/'manual.js')
shutil.copyfile(root/'bin/zionjs/jquery.js',out/'jquery.js')
shutil.copyfile(root/'licenses/jquery.LICENSE.txt',out/'jquery.LICENSE.txt')
repo = 'https://github.com/cexer/zionjs'
version = re.search(r'#define ZIONJS_FILE_VERSION_STRING "([\d.]+)"',
                    (root/'src/version.h').read_text('ascii'))[1]
source = repo+'/blob/master/'
xml_names = {'button': 'pushbutton', 'label': 'static', 'input': 'editbox', 'textbox': 'editbox · multiline', 'check': 'checkbox', 'select': 'dropbox', 'option': 'dropbox / item', 'grid': 'gridbox', 'menu': 'menubox', 'menuitem': 'menubox / item', 'menusep': 'menubox / separator', 'listitem': 'listbox / item', 'image': 'imagebox', 'confirm': 'messagebox'}
components = root/'bin/zionjs/components'
rows = [line.split('|') for line in (base/'components.txt').read_text('utf8').splitlines() if line]
# A compound component stores its child templates in the same ZUT source file.
sources = {}
for file in components.rglob('*.zut'):
    document=read_zut(file)
    assert document.tag=='zui'
    for node in document.findall('template'):
        name=node.attrib['name']
        assert name not in sources, name
        sources[name]=file


def component_name(slug):
    templates = {'textbox':'editbox','option':'dropitem','column':'gridcol','row':'gridrow',
                 'cell':'gridcell','listitem':'listitem','menuitem':'menuitem','menusep':'menusep'}
    return templates.get(slug,xml_names.get(slug,slug))


assert {component_name(r[0]) for r in rows}==set(sources)
groups=[('Window','窗口','window panel groupbox statusbar'),('Layout','排版','hlayout vlayout tilelayout autolayout hsplitter vsplitter'),('Forms','表单','label button input check select slider textbox'),('Data','数据','grid column row cell listbox listitem option image'),('Navigation','导航','tabstrip tablayout tab'),('Dialogs and menus','对话框与菜单','confirm menu menuitem menusep'),('Framework parts','内部模板','attributes root titlebar tooltip')]

guides=[
 ('index','1. Minimal demo','1. 最小演示'),
 ('concepts','2. Concepts & architecture','2. 概念与架构'),
 ('templates','Authoring component templates','编写组件模板'),
 ('components','Integrating components in business code','在业务中接入组件'),
 ('bridge','C host integration and testing','C 宿主集成与测试'),
 ('themes','Themes & adaptation','主题与适配'),
 ('locale','Languages & localization','多语言'),
 ('zdevtools','Debug & Inspect','调试与检查'),
 ('release','Build, test & deploy','构建、测试与发布'),
 ('template-syntax','Template syntax reference','模板语法参考'),
 ('api','C API reference','C 接口参考'),
 ('javascript','JavaScript API reference','JavaScript 接口参考')]
start_keys=['index','concepts']
guide_keys=['templates','components','bridge','themes','locale','zdevtools','release']
reference_keys=['template-syntax','api','javascript']
examples={
 '@tabs': """<tabstrip height="auto">
  <tab title="Home" target="home"/>
  <tab title="Logs" target="logs"/>
</tabstrip>
<tablayout>
  <panel id="home"><static>Home</static></panel>
  <panel id="logs"><static>Logs</static></panel>
</tablayout>""",
 '@menu': """<gridbox id="jobs">
  <column width="100%" title="Job" field="name"/>
  <menubox>
    <item command="done" title="Done" checked="eval:data.done"/>
    <separator/>
    <item command="run" title="Run" visible="call:canRun">
      <script embed="true"><![CDATA[
        function canRun(dom, data) {
          return !!data && !data.done;
        }
      ]]></script>
    </item>
  </menubox>
</gridbox>"""}
def code(text):
    return '<pre><button>'+t('Copy','复制')+'</button><span>'+esc(text.strip())+'</span></pre>'
def md(s):
    def inline(v):
        v=re.sub(r'\*\*(.+?)\*\*',r'<strong>\1</strong>',esc(v))
        v=re.sub(r'`([^`]+)`',r'<code>\1</code>',v)
        def link(m):
            a,url=m.groups()
            if url.startswith('https://cexer.github.io/zionjs/'): url=url.rsplit('/',1)[-1]
            if not url.startswith('https://') and '.html' not in url: url=source+url
            return f'<a href="{url}">{a}</a>'
        return re.sub(r'\[(.+?)\]\((.+?)\)',link,v)
    html=''
    for i,block in enumerate(s.split('```')):
        if i%2:
            html+=code(block.partition('\n')[2])
            continue
        for p in block.strip().split('\n\n'):
            lines=[x.rstrip() for x in p.splitlines()]
            if len(lines)>=2 and lines[0].strip().startswith('|') and re.match(r'^\|?[\s:|-]+\|?$', lines[1].strip()):
                def cells(line): return [c.strip() for c in line.strip().strip('|').split('|')]
                head=cells(lines[0])
                html+='<div class="spec"><table><thead><tr>'+''.join('<th scope="col">'+inline(c)+'</th>' for c in head)+'</tr></thead><tbody>'
                for row in lines[2:]:
                    if row.strip(): html+='<tr>'+''.join('<td>'+inline(c)+'</td>' for c in cells(row))+'</tr>'
                html+='</tbody></table></div>'
                continue
            if p.startswith('## '):
                title=p[3:]
                anchor=re.match(r'^(.*?)\s*\{#([\w-]+)\}$',title)
                if anchor: html+=f'<h2 id="{anchor[2]}">'+inline(anchor[1])+'</h2>'
                else: html+='<h2>'+inline(title)+'</h2>'
            elif p.startswith('### '):html+='<h3>'+inline(p[4:])+'</h3>'
            elif re.match(r'^(1\. |- )',p):
                tag='ul' if p.startswith('- ') else 'ol'
                html+='<'+tag+'>'+''.join('<li>'+inline(re.sub(r'^(\d+\. |- )','',line))+'</li>' for line in p.splitlines())+'</'+tag+'>'
            elif p: html+='<p>'+inline(p)+'</p>'
    return html

def outline(body):
    # The generator emits headings directly or inside an anchored API group/article.
    links=[]
    def heading(match):
        parent, level, anchor, title=match.groups()
        target=anchor or parent
        if not target:
            target=f'section-{len(links)+1}'
        label=re.sub(r'<[^>]*>', '', title)
        links.append(f'<a class="level-{level}" href="#{target}">{label}</a>')
        if parent or anchor:
            return match[0]
        return f'<h{level} id="{target}">{title}</h{level}>'
    pattern=r'(?:(?:<article|<section class="api-group") id="([^"]+)">)?<h([23])(?: id="([^"]+)")?>(.*?)</h\2>'
    body=re.sub(pattern,heading,body,flags=re.S)
    label=t('On this page','本页目录')
    toc=(f'<nav class="toc" aria-label="{label}"><b>{label}</b>'
         f'<button type="button" aria-controls="chapters" aria-expanded="false">{label}</button>'
         f'<div id="chapters">{"".join(links)}</div></nav>')
    return body,toc


def page(key,title,body,section):
    body,toc=outline(body)
    nav=''
    for group,links in sections:
        nav+=f'<section><b>{group}</b>'
        for slug,label in links:
            active=' aria-current="page"' if slug==key else ''
            nav+=f'<a{active} data-key="{slug} {xml_names.get(slug,slug)}" href="{slug}.html">{label}</a>'
        nav+='</section>'
    i=order.index(key)
    prev=order[i-1] if i else ''
    nex=order[(i+1)%len(order)]
    prefix='../' if zh else ''
    path=out/'zh' if zh else out
    path.mkdir(exist_ok=True)
    alt=('../' if zh else 'zh/')+key+'.html'
    doc=f"""<!doctype html>
<html lang="{t('en','zh-CN')}"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} · ZionJS</title><link rel="stylesheet" href="{prefix}site.css">
<header><button id="toggle" aria-label="{t('Menu','目录')}">☰</button><a class="brand" href="index.html"><i></i>ZionJS</a><small>{version} · x64 / ABI 1.0</small><a href="{alt}">{t('简体中文','English')}</a><a href="{repo}">GitHub ↗</a></header>
<div class="wrap"><aside><input type="search" aria-label="{t('Filter','筛选')}" placeholder="{t('Find a guide or control…','查找指南或组件…')}"><nav>{nav}</nav></aside>{toc}
<main><div class="eyebrow">{section}</div><h1>{title}</h1>{body}
<footer><span>"""
    if prev:doc+=f'<a href="{prev}.html">← {labels[prev]}</a>'
    doc+=f'</span><a href="{nex}.html">{labels[nex]} →</a></footer></main></div>'
    doc+=f'<script src="{prefix}jquery.js"></script><script src="{prefix}manual.js"></script></html>'
    (path/(key+'.html')).write_text(doc,encoding='utf8')

controls_order = [row[0] for row in rows]
for zh in (0,1):
    def t(en,cn):return cn if zh else en
    labels={r[0]:r[1+zh] for r in guides+rows}
    for r in rows:
        key=r[0]
        labels[key]=r[1+zh]+' · '+xml_names.get(key,key)
    order=[k for k,_,_ in guides]+controls_order
    sections=[(t('Start here','从这里开始'),[(k,labels[k]) for k in start_keys]),
              (t('Guides','指南'),[(k,labels[k]) for k in guide_keys]),
              (t('Reference','参考'),[(k,labels[k]) for k in reference_keys])]
    for en,cn,keys in groups:
        sections.append((t(en,cn),[(k,labels[k]) for k in keys.split()]))
    for r in rows:
        key=r[0]
        group=next(n for n,links in sections if (key,labels[key]) in links)
        text='<p class="lead">'+esc(r[4+zh])+'</p>'
        text+='<p class="jump">'+''.join(f'<a href="#{anchor}">{t(en,cn)}</a>' for anchor,en,cn in [
            ('parameters','Parameters','参数'),('events','Events','事件'),('example','Example','用法示例'),('template','Source','模板源码')])+'</p>'
        text+=screenshot(zh,key,r[1+zh])
        if key=="menuitem":
            text+='<p><a href="templates.html">'+t('Dynamic attributes and bindings','动态属性与绑定')+'</a></p>'
        if key=="confirm":
            text+=md((base/t("en","zh")/"messagebox.md").read_text("utf8"))
        if key=="window":
            text+=md((base/t("en","zh")/"window.md").read_text("utf8"))
        if key in ("root","attributes"):
            lesson=(base/("zh" if zh else "en")/"template-syntax.md").read_text("utf8")
            start="## 9." if key=="attributes" else "## 10."
            end="## 10." if key=="attributes" else "### "+("从静态" if zh else "From markup")
            text+='<section class="lesson">'+md(lesson.split(start,1)[1].split(end,1)[0].split("\n",1)[1].strip())+'</section>'
        text+=js_reference.component(key,zh)
        text+='<div class="detail">'+esc(r[6+zh])+'</div>'
        text+='<h2 id="example">'+t('Example','用法示例')+'</h2>'+code(examples.get(r[8],r[8]).replace('~','\n').replace('§','|'))
        if len(r)>9:
            text+='<p>'+t('In the window’s application script','在窗口加载的业务脚本中绑定')+'</p>'
            text+=code('ZionJS.ready(function () {\n    '+r[9].replace('~','\n    ')+'\n});')
        path=sources[component_name(key)]
        text+='<h2 id="template">'+t('Template','模板源码')+'</h2><details><summary>'+path.name+'</summary>'+code(path.read_text('utf8'))+'</details>'
        text+='<a href="'+source+path.relative_to(root).as_posix()+'">GitHub ↗</a>'
        declaration=read_zut(path)
        for script in declaration.findall("script[@src]"):
            src=script.get("src")
            if src=="solver.js": continue
            module=path.parent/src
            text+='<details><summary>'+module.name+'</summary>'+code(module.read_text('utf8'))+'</details>'
        styles=declaration.findall("style[@src]")
        if styles:
            text+=md(t("### [Component styles](themes.html)", "### [组件样式](themes.html)"))
        for style in styles:
            css=(path.parent/style.get("src")).resolve()
            assert css.is_relative_to(components.resolve()) and css.is_file(), css
            text+='<details><summary>'+css.name+'</summary>'+code(css.read_text('utf8'))+'<a href="'+source+css.relative_to(root).as_posix()+'">GitHub ↗</a></details>'
        page(key,xml_names.get(key,key),text,group+' / '+labels[key])

    for slug,en,cn in guides:
        if slug=='javascript':
            body=js_reference.reference(zh,code)
        elif slug=='api':
            body=reference(zh,code,md)
        elif slug=='index':
            guide=(base/('zh' if zh else 'en')/'index.md').read_text('utf8')
            body=md(guide).replace('<p>&lt;!-- COUNTER_SHOT --&gt;</p>',counter_shot(zh))
        else:
            guide=(base/('zh' if zh else 'en')/(slug+'.md')).read_text('utf8')
            if slug in ('templates','template-syntax'):
                guide=guide.replace('<!-- MESSAGEBOX_ZUT -->',sources['messagebox'].read_text('utf8').strip())
            body=md(guide)
            body=body.replace('<p>&lt;!-- COUNTER_SHOT --&gt;</p>',counter_shot(zh))
            if slug=='zdevtools':
                (out/'images').mkdir(exist_ok=True)
                shots=[
                    ('INSPECTOR','zdevtools','Gallery XML, box model and console','画廊 XML、盒模型和控制台'),
                    ('JS_SHOT','sources','JavaScript breakpoint, value tip and expanded item.details','JS 断点、变量提示和展开的 item.details'),
                    ('LUA_SHOT','lua','Lua replay at line 6 with count and this.start','Lua 重放在第 6 行暂停，显示 count 和 this.start'),
                    ('TRAY_INSPECT','ztrayit-inspect','ZTrayIt checkbox in Elements with box model and console','在元素中检查 ZTrayIt 复选框的盒模型和控制台结果'),
                    ('TRAY_SHOT','ztrayit','ZTrayIt at view.js line 24 with the checkbox tooltip key','ZTrayIt 在 view.js 第 24 行查看复选框提示键')]
                for marker,stem,en,cn in shots:
                    image=stem+'-'+t('en_US','zh_CN')+'.png'
                    shutil.copyfile(root/'docs/images'/image,out/'images'/image)
                    src=('../' if zh else '')+'images/'+image
                    alt=t(en,cn)
                    body=body.replace(f'<p>&lt;!-- {marker} --&gt;</p>',
                        f'<div class="cover"><a href="{src}"><img src="{src}" alt="{alt}"></a></div>')
            if slug=='themes':
                body=body.replace('<p>&lt;!-- GALLERY_PREVIEW --&gt;</p>',overview(zh,preview_only=True))
        section=sections[0][0] if slug in start_keys else (sections[2][0] if slug in reference_keys else sections[1][0])
        page(slug,t(en,cn),body,section)
    print(len(order),'pages',t('English','Chinese'))
