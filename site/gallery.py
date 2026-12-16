"""Viewports in the unmodified 760 x 470 WKE gallery captures."""
regions = {
    'window':('main',0,0,760,470),
    'titlebar':('main',0,0,760,42),
    'statusbar':('main',0,436,760,34),
    'tabstrip tab':('main',8,78,260,60),
    'panel tablayout':('main',9,80,742,364),
    'groupbox attributes':('main',20,119,275,318),
    'label input':('main',30,143,256,82),
    'select option':('main',30,205,256,69),
    'check':('main',30,260,256,56),
    'slider':('main',30,301,256,74),
    'button':('main',30,374,256,53),
    'hlayout':('main',7,30,746,64),
    'vlayout':('main',294,117,448,319),
    'grid':('main',295,119,447,246),
    'column':('main',296,145,444,97),
    'cell image':('main',296,168,206,91),
    'row':('main',297,171,444,89),
    'textbox':('main',295,354,446,81),
    'tooltip':('tooltip',28,378,509,76),
    'menu menuitem menusep':('menu',296,166,443,197),
    'confirm':('confirm',148,137,451,160),
    'listbox':('panes',20,117,184,318),
    'listitem':('panes',20,117,184,115),
    'splitter':('panes',20,120,495,305),
    'autolayout':('panes',204,118,538,181),
    'tilelayout':('panes',203,280,539,111),
}
areas={k:v for names,v in regions.items() for k in names.split()}


def screenshot(lang,key,heading):
    scene,x,y,w,h=areas[key]
    url=('../' if lang else '')+'gallery/'+('zh_CN' if lang else 'en_US')+'/'
    modern='现代主题' if lang else 'Modern'
    hint='单击图片查看完整窗口' if lang else 'Open full window'
    block='<div class="preview"><div class="themes">'
    for skin,title in [('win98','Win98'),('default',modern)]:
        block+=f'<button type="button" aria-pressed="{str(skin=="win98").lower()}">{title}</button>'
    block+='</div>'
    for skin,title in [('win98','Win98'),('default',modern)]:
        path=f'{url}{skin}-{scene}.png'
        hidden='' if skin=='win98' else ' hidden'
        block+=f'''<a{hidden} href="{path}" class="sample" style="max-width:{w}px;aspect-ratio:{w}/{h}">
<img src="{path}" alt="{heading} · {title}" style="width:{76000/w}%;left:{-100*x/w}%;top:{-100*y/h}%"></a>'''
    return block+f'<small>{hint}</small></div>'


def overview(lang):
    url=('../' if lang else '')+'gallery/'+('zh_CN' if lang else 'en_US')+'/'
    title='同一份 XML，两套主题' if lang else 'One XML view, two themes'
    hint=('示例默认使用 Win98。选择现代主题可写 theme="default"。点击图片放大。'
          if lang else 'Examples use Win98 by default. Set theme="default" for Modern. Select an image to enlarge.')
    result=f'<h2>{title}</h2><p>{hint}</p><div class="twins">'
    for skin,name in [('win98','Win98'),('default','现代主题' if lang else 'Modern')]:
        path=url+skin+'-main.png'
        result+=f'<a href="{path}"><img width="760" height="470" alt="{name}" src="{path}">{name}</a>'
    return result+'</div><pre>bin\\tests.exe gallary.xml\nbin\\tests.exe gallary.xml --alternate</pre>'
