"""Generate a static bilingual manual. No network requests or external packages."""
from pathlib import Path
from html import escape as esc
import re, shutil
import xml.etree.ElementTree as ET
from gallery import screenshot, overview
from c_api import reference
import js_reference
base = Path(__file__).resolve().parent
root = base.parent
out = root/'build/pages'
out.mkdir(exist_ok=True,parents=True)
(out/'.nojekyll').touch()
shutil.copyfile(base/'site.css',out/'site.css')
repo = 'https://github.com/cexer/zionjs'
source = repo+'/blob/master/'
xml_names = {'button': 'pushbutton', 'label': 'static', 'input': 'editbox', 'textbox': 'editbox · multiline', 'check': 'checkbox', 'select': 'dropbox', 'option': 'dropbox / item', 'grid': 'gridbox', 'menu': 'menubox', 'menuitem': 'menubox / item', 'menusep': 'menubox / separator', 'listitem': 'listbox / item', 'image': 'imagebox', 'confirm': 'messagebox'}
components = root/'bin/zionjs/components'
rows = [line.split('|') for line in (base/'components.txt').read_text('utf8').splitlines() if line]
# A compound component stores its child templates in the same ZUT source file.
sources = {}
for file in components.glob('*.zut'):
    document=ET.parse(file).getroot()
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
groups=[('Window','窗口','window panel groupbox statusbar'),('Layout','排版','hlayout vlayout tilelayout autolayout splitter'),('Forms','表单','label button input check select slider textbox'),('Data','数据','grid column row cell listbox listitem option image'),('Navigation','导航','tabstrip tablayout tab'),('Dialogs and menus','对话框与菜单','confirm menu menuitem menusep'),('Framework parts','内部模板','attributes titlebar tooltip')]

guides=[
 ('index','Get started','快速开始'),
 ('templates','Templates & XML','模板与 XML'),
 ('bridge','C API & events','C 接口与事件'),
 ('api','C function reference','C 函数参考'),
 ('javascript','JavaScript API','JavaScript 接口'),
 ('locale','Languages','多语言'),
 ('themes','Themes','主题'),
 ('release','Build & deploy','构建与发布')]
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
            if not url.startswith('https://') and not url.endswith('.html'): url=source+url
            return f'<a href="{url}">{a}</a>'
        return re.sub(r'\[(.+?)\]\((.+?)\)',link,v)
    html=''
    for i,block in enumerate(s.split('```')):
        if i%2:
            html+=code(block.partition('\n')[2])
            continue
        for p in block.strip().split('\n\n'):
            if p.startswith('## '):html+='<h2>'+inline(p[3:])+'</h2>'
            elif p.startswith('### '):html+='<h3>'+inline(p[4:])+'</h3>'
            elif re.match(r'^(1\. |- )',p):
                tag='ul' if p.startswith('- ') else 'ol'
                html+='<'+tag+'>'+''.join('<li>'+inline(re.sub(r'^(\d+\. |- )','',line))+'</li>' for line in p.splitlines())+'</'+tag+'>'
            elif p: html+='<p>'+inline(p)+'</p>'
    return html

def page(key,title,body,section):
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
<header><button id="toggle" aria-label="{t('Menu','目录')}">☰</button><a class="brand" href="index.html"><i></i>ZionJS</a><small>1.0.0.17 · x64 / ABI 1.0</small><a href="{alt}">{t('简体中文','English')}</a><a href="{repo}">GitHub ↗</a></header>
<div class="wrap"><aside><input type="search" aria-label="{t('Filter','筛选')}" placeholder="{t('Find a guide or control…','查找指南或组件…')}"><nav>{nav}</nav></aside>
<main><div class="eyebrow">{section}</div><h1>{title}</h1>{body}
<footer><span>"""
    if prev:doc+=f'<a href="{prev}.html">← {labels[prev]}</a>'
    doc+=f'</span><a href="{nex}.html">{labels[nex]} →</a></footer></main></div>'
    doc+="""
<script>
const apiFilter=document.getElementById('api-filter');
if(apiFilter){
 apiFilter.oninput=()=>{
  const q=apiFilter.value.trim().toLowerCase();
  let matches=0;
  for(const group of document.querySelectorAll('.api-group')){
   let visible=0;
   for(const item of group.querySelectorAll('article')){
    item.hidden=!item.textContent.toLowerCase().includes(q);
    if(!item.hidden)visible++;
   }
   group.hidden=!visible;
   matches+=visible;
  }
  document.getElementById('api-empty').hidden=matches!==0;
 };
 const other=document.querySelector('header a[href$=".html"]');
 if(other){
  const target=other.getAttribute('href');
  const sync=()=>other.href=target+location.hash;
  sync();
  window.addEventListener('hashchange',sync);
 }
}
document.querySelectorAll('.preview').forEach(box=>{
 const buttons=box.querySelectorAll('button'),links=box.querySelectorAll('a');
 buttons.forEach((button,i)=>button.onclick=()=>{
  buttons.forEach((b,j)=>{b.setAttribute('aria-pressed',String(i===j));links[j].hidden=i!==j});
 });
});
const aside=document.querySelector('aside'),input=document.querySelector('input');
function reveal(){const active=document.querySelector('[aria-current]');if(active.offsetTop>aside.clientHeight-60)aside.scrollTop=active.offsetTop-140}
reveal();
document.getElementById('toggle').onclick=()=>{aside.classList.toggle('open');reveal()};
document.onkeydown=e=>{if(e.key==='Escape')aside.classList.remove('open')};
input.oninput=()=>{
 const q=input.value.toLowerCase().trim().replace(/^zui-/,'');
 for(const section of document.querySelectorAll('nav section')){
  let count=0;
  for(const a of section.querySelectorAll('a')){
   a.hidden=!(a.dataset.key+' '+a.textContent).toLowerCase().includes(q);
   if(!a.hidden)count++;
  }
  section.hidden=!count;
 }
};
for(const b of document.querySelectorAll('pre button'))b.onclick=async()=>{
 const old=b.textContent;
 try{await navigator.clipboard.writeText(b.nextElementSibling.textContent);b.textContent='✓'}
 catch(e){window.getSelection().selectAllChildren(b.nextElementSibling)}
 setTimeout(()=>b.textContent=old,1400)
};
</script></html>"""
    (path/(key+'.html')).write_text(doc,encoding='utf8')

controls_order = [row[0] for row in rows]
for zh in (0,1):
    def t(en,cn):return cn if zh else en
    labels={r[0]:r[1+zh] for r in guides+rows}
    for key in controls_order:
        tag=xml_names.get(key,key)
        labels[key]=tag+' · '+labels[key] if zh else tag
    order=list(labels)
    sections=[(t('Guides','指南'),[(k,labels[k]) for k,_,_ in guides])]
    for en,cn,keys in groups:
        sections.append((t(en,cn),[(k,labels[k]) for k in keys.split()]))
    readme=(root/t('README.md','README.zh_CN.md')).read_text('utf8')
    intro=readme.split('\n\n',2)[2].split(t('## Component index','## 组件索引'))[0]
    first,rest=intro.split('\n\n',1)
    rest="## "+rest.split("## ",1)[1]
    demo='<div class="demo"><div class="win"><strong>Counter</strong><button onclick="this.nextElementSibling.value++">+1</button><output>0</output></div></div>'
    page('index',t('Your first desktop window','创建第一个桌面窗口'),'<p class="lead">'+esc(first)+'</p>'+md(t('[Download source and x64 binaries](https://github.com/cexer/zionjs/archive/refs/heads/master.zip) · [Template syntax](templates.html) · [JavaScript API](javascript.html)','[下载源码和 x64 产物](https://github.com/cexer/zionjs/archive/refs/heads/master.zip) · [模板语法](templates.html) · [JavaScript API](javascript.html)'))+overview(zh)+demo+
         '<small>'+t('Interactive browser illustration. Run the C example below to exercise the native bridge.','网页交互示意。运行下面的 C 示例可验证真实原生桥。')+'</small>'+md(rest),sections[0][0])
    for r in rows:
        key=r[0]
        group=next(n for n,links in sections if (key,labels[key]) in links)
        text='<p class="lead">'+esc(r[4+zh])+'</p>'
        text+='<p class="jump">'+''.join(f'<a href="#{anchor}">{t(en,cn)}</a>' for anchor,en,cn in [
            ('parameters','Parameters','参数'),('events','Events','事件'),('example','Example','用法示例'),('template','Source','模板源码')])+'</p>'
        text+=screenshot(zh,key,r[1+zh])
        if key=="menuitem":
            text+=md((base/t("en","zh")/"bindings.md").read_text("utf8"))
        if key=="confirm":
            text+=md((base/t("en","zh")/"messagebox.md").read_text("utf8"))
        if key=="window":
            text+=md((base/t("en","zh")/"window.md").read_text("utf8"))
        text+=js_reference.component(key,zh)
        text+='<div class="detail">'+esc(r[6+zh])+'</div>'
        text+='<h2 id="example">'+t('Example','用法示例')+'</h2>'+code(examples.get(r[8],r[8]).replace('~','\n').replace('§','|'))
        if len(r)>9:
            text+='<p>'+t('In the window’s application script','在窗口加载的业务脚本中绑定')+'</p>'
            text+=code('ZionJS.ready(function () {\n    '+r[9].replace('~','\n    ')+'\n});')
        path=sources[component_name(key)]
        text+='<h2 id="template">'+t('Template','模板源码')+'</h2><details><summary>'+path.name+'</summary>'+code(path.read_text('utf8'))+'</details>'
        text+='<a href="'+source+path.relative_to(root).as_posix()+'">GitHub ↗</a>'
        page(key,xml_names.get(key,key),text,group+' / '+labels[key])

    for slug,en,cn in guides[1:]:
        if slug=='javascript':
            body=js_reference.reference(zh,code)
        elif slug=='api':
            body=reference(zh,code,md)
        else:
            guide=(base/('zh' if zh else 'en')/(slug+'.md')).read_text('utf8')
            if slug=='templates':
                guide=guide.replace('<!-- MESSAGEBOX_ZUT -->',sources['messagebox'].read_text('utf8').strip())
            body=md(guide)
            if slug=='themes':
                body=body.replace('<p>&lt;!-- GALLERY_PREVIEW --&gt;</p>',overview(zh,preview_only=True))
        page(slug,t(en,cn),body,sections[0][0])
    print(len(order),'pages',t('English','Chinese'))
