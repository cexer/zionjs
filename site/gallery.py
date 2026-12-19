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
    'hsplitter':('panes',20,120,495,305),
    'vsplitter':('vsplitter',190,75,570,515),
    'root':('root',190,75,570,215),
    'autolayout':('panes',204,118,538,181),
    'tilelayout':('panes',203,280,539,111),
}
areas={k:v for names,v in regions.items() for k in names.split()}


def themes(lang):
    return [('win98','Win98'),('winxp','Windows XP'),('modern','现代主题' if lang else 'Modern')]


def screenshot(lang,key,heading):
    scene,x,y,w,h=areas[key]
    full_width=1140 if scene in ('vsplitter','root') else 760
    url=('../' if lang else '')+'gallery/'+('zh_CN' if lang else 'en_US')+'/'
    hint='单击图片查看完整窗口' if lang else 'Open full window'
    block='<div class="preview"><div class="themes">'
    for skin,title in themes(lang):
        block+=f'<button type="button" aria-pressed="{str(skin=="win98").lower()}">{title}</button>'
    block+='</div>'
    for skin,title in themes(lang):
        path=f'{url}{skin}-{scene}.png'
        hidden='' if skin=='win98' else ' hidden'
        block+=f'''<a{hidden} href="{path}" class="sample" style="max-width:{w}px;aspect-ratio:{w}/{h}">
<img src="{path}" alt="{heading} · {title}" style="width:{full_width*100/w}%;left:{-100*x/w}%;top:{-100*y/h}%"></a>'''
    return block+f'<small>{hint}</small></div>'


def counter_shot(lang):
    url=('../' if lang else '')+'gallery/'+('zh_CN' if lang else 'en_US')+'/counter.png'
    hint='单击图片查看原图' if lang else 'Select the image for a full-size view'
    alt='Counter 窗口截图' if lang else 'Counter window screenshot'
    return (f'<div class="preview"><a class="shot" href="{url}">'
            f'<img width="480" height="320" src="{url}" alt="{alt}"></a>'
            f'<small>{hint}</small></div>')


def overview(lang,preview_only=False):
    url=('../' if lang else '')+'gallery/'+('zh_CN' if lang else 'en_US')+'/'
    title='同一份 XML，三种主题' if lang else 'One XML view, three themes'
    hint=('选择下方主题，比较同一份组件画廊在 Win98、XP 和现代主题下的效果。'
          if lang else 'Switch themes below to compare the same component gallery in Win98, Windows XP and Modern.')
    result='' if preview_only else f'<h2>{title}</h2><p>{hint}</p>'
    result+='<div class="preview cover"><div class="themes">'
    for skin,name in themes(lang):
        result+=f'<button type="button" aria-pressed="{str(skin=="win98").lower()}">{name}</button>'
    result+='</div>'
    for skin,name in themes(lang):
        path=url+skin+'-gallery.png'
        hidden='' if skin=='win98' else ' hidden'
        result+=f'<a{hidden} href="{path}"><img width="1140" height="680" alt="ZionJS · {name}" src="{path}"></a>'
    return result+'<small>'+('点击图片查看原图' if lang else 'Select the image for a full-size view')+'</small></div>'
