"""Exercise the real release compiler in smoke.py's temporary SDK."""
def verify(z, home):
    import re
    # Ignore alignment between attributes, keeping text and attribute values exact.
    def attr_spaces(html):
        return re.sub(rb'(?:(?<=")|(?<=disabled))\n[ \t]+(?=[a-z][a-z-]*(?:=|[ >]))', b' ', html)
    def parse(source, *expected):
        data=z.zionjsParseTemplate(source.encode("utf8"))
        if not expected:
            assert data is None and z.zionjsGetLastError(), source
            return
        assert data, (source,z.zionjsGetLastError())
        for token in expected:
            assert token.encode() in attr_spaces(data), (source,token,data)

    parse('<div>A &amp; B <strong>bold</strong> <em>C</em>!<pushbutton>Go</pushbutton></div>',
          'A &amp; B <strong>bold</strong> <em>C</em>!<button type="button" zui-init="pushbutton" class="zui-pushbutton">Go</button>')
    parse('<svg viewBox="0 0 2 2"><image href="a.png"/></svg>', 'viewBox="0 0 2 2"', '<image href="a.png"></image>')
    parse('<dropbox><item value="zh" selected="true">中文</item><option value="en">EN</option></dropbox>',
          '<option class="zui-dropitem" value="zh" selected>中文</option><option value="en">EN</option>')
    parse('<gridbox><column title="File"/><row><cell>A &amp; B</cell></row></gridbox>',
          '<tbody><tr class="zui-gridrow"><td class="zui-gridcell">A &amp; B</td></tr></tbody>')
    parse('<menubox><item label="Run" command="run"/><separator/><item label="Exit" command="exit"/></menubox>',
          'Run</span>', '</button><hr class="zui-menusep"><button', 'Exit</span>')
    parse('<slider id="volume" output="reading"/>', 'output="reading"><output class="zui-slider-output" width="auto" id="reading" for="volume"></output>')
    # A condition belongs to the component root, not its inner input.
    markup=z.zionjsParseTemplate(b"""<checkbox id="notify" disabled="eval:data.readonly"
        visible="eval:data.count &lt; 3 &amp;&amp; this.title !== &quot;hide&quot;"
        custom-flag="attr:state" title="Notify"/>""")
    assert markup,z.zionjsGetLastError()
    label,control=markup.split(b'<input',1)
    assert b'custom-flag-if="attr:state"' in label and b'disabled-if="eval:data.readonly"' in label
    assert b'visible-if="eval:data.count &lt; 3 &amp;&amp; this.title !== &quot;hide&quot;"' in label
    assert b'id="notify"' in control and b'-if=' not in control and b' disabled' not in control
    parse('<pushbutton disabled="false" label="Test"/>','class="zui-pushbutton" i18n="Test"')
    parse('<input value="eval:data.name"/>','value="eval:data.name"')
    for bad in ['<pushbutton visible="eval:"/>',
                '<pushbutton><script embed="true" src="x.js"/></pushbutton>',
                '<pushbutton><script embed="true"/></pushbutton>']:
        parse(bad)
    print("Binding root, escaping, static attributes, native HTML and invalid embed checks passed")
    parse('<imagebox src="logo.png" alt="Logo"/>','<img class="zui-imagebox" src="logo.png" alt="Logo">')
    parse('<editbox readonly="true"/>','type="text" zui-init="editbox" class="zui-editbox" readonly')
    parse('<editbox multiline="true">A &amp; B</editbox>','<textarea zui-init="editbox" class="zui-editbox">A &amp; B</textarea>')
    parse('<editbox multiline="true" readonly="true">Log</editbox>','aria-readonly="true"', '>Log</pre>')
    for bad in ('<item/>','<tab/>','<titlebar/>','<cell/>','<row/>','<separator/>',
                '<gridbox><cell/></gridbox>', '<listbox><column/></listbox>',
                '<menubox><div/></menubox>','<dropbox><separator/></dropbox>'):
        parse(bad)

    templates = home / "zionjs/components"
    assert "messagebox" not in (templates/"window/window.zut").read_text("utf8")
    assert 'id="zui-okcancelbox"' in (templates/"messagebox/messagebox.zut").read_text("utf8")
    default=z.zionjsParseTemplate(b'<window id="root"><static>content</static></window>')
    assert default.count(b'class="zui-messagebox"')==1 and default.count(b'id="root"')==1
    assert default.count(b'>content</label>')==1
    assert b'zui-messagebox' not in z.zionjsParseTemplate(b'<static>plain</static>')

    # Only the frame layout owns the title/content tracks.
    assert not (templates/"titlebar/titlebar.zut").exists()
    shell=(templates/"window/window.zut").read_text("utf8")
    assert shell.index('<template name="titlebar" private="true">') < shell.index('<template name="window"')
    assert all(word not in shell for word in ('editmenu','menubox','editbox.js','id="menu"'))
    assert '<menubox id="editmenu">' in (templates/"editbox/editbox.zut").read_text("utf8")
    assert '<menubox id="menu"/>' in (templates/"menubox/menubox.zut").read_text("utf8")
    assert default.count(b'id="editmenu"')==1 and default.count(b'id="menu"')==1
    parse('<window axis="vertical"/>')
    parse('<panel border="round"/>')
    parse('<panel border="true" class="demo"/>', 'class="zui-panel zui-frame demo"')
    for value in ('', ' border="false"', ' border="0"'):
        node=z.zionjsParseTemplate(('<panel'+value+'/>').encode())
        assert node and b'zui-frame' not in node and b'border=' not in node
    print("Window and borderless content use real layout/panel templates; panel border flags passed")
    # One detached bank per window. Caller attributes and child content stay local.
    doc=z.zionjsParseTemplate(b"""<window id="main" class="studio">
      <tablayout id="pages-a"><panel id="one"/></tablayout>
      <tablayout id="pages-b"><panel id="two"/></tablayout>
      <messagebox id="custom" class="ask"><pushbutton command="retry">Retry</pushbutton></messagebox>
      <listbox><item><static>File</static></item></listbox>
      <dropbox><item value="save">Save</item></dropbox>
    </window>""")
    assert doc, z.zionjsGetLastError()
    assert doc.count(b'id="zui-templates"') == 1
    body, bank = doc.split(b'id="zui-templates"')
    assert body.count(b'id="main"')==1 and b'class="zui-window studio"' in body
    assert b'class="zui-messagebox ask"' in body and body.count(b'invoke="retry"')==1
    assert b'zui-listitem' in body and b'zui-dropitem' in body
    assert bank.count(b'pages="true"')==2 and all(bank.count(x)==1 for x in (b'id="one"',b'id="two"'))
    assert not any(x in bank for x in (b'id="main"',b'id="custom"',b'invoke="retry"'))
    assert bank.count(b'id="zui-okcancelbox"')==1
    assert bank.count(b'invoke="accept"')==bank.count(b'invoke="cancel"')==1
    assert b'invoke="accept"' not in body and b'invoke="cancel"' not in body
    parse('<messagebox id="empty"/>')
    parse('<window><panel id="zui-okcancelbox"/></window>')

    # Reject the prefix at the XML boundary, even inside native subtrees.
    for file in (home/"zionjs/components").rglob("*.zut"):
        parse("<zui-"+file.stem+"/>")
    for bad in ("<window><div><zui-static/></div></window>",
                "<listbox><zui-listitem/></listbox>",
                "<gridbox><zui-gridcol/></gridbox>",
                "<menubox><zui-menuitem/></menubox>",
                "<tabstrip><zui-tab/></tabstrip>",
                "<svg><zui-imagebox/></svg>", "<html:zui-pushbutton/>"):
        parse(bad)

    local=home/"app/components"
    local.mkdir()
    sample=home/"app/mixed.xml"
    sample.write_text('<window><select name="id"><option>One</option></select><html:select id="original"/></window>',"utf8")
    override=local/"select.zut"
    template='<?xml version="1.0" encoding="UTF-8"?><zui><template name="select" override="true"><section><select @{attributes}>{{ children() }}</select></section></template></zui>'
    override.write_text(template.replace(' override="true"',''),"utf8")
    assert not z.zionjsParseTemplateFile(b"app/mixed.xml")
    override.write_text(template,"utf8")
    output=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert output and b'<section><select name="id"><option>One</option></select></section><select id="original"></select>' in output, z.zionjsGetLastError()
    parse('<select name="raw"/>','<select name="raw"></select>')
    override.unlink()
    # An instance may precede its definition. The compiler resolves every file first.
    test_file=local/"sample.zut"
    sample.write_text('<window/>',"utf8")
    declaration='<?xml version="1.0" encoding="UTF-8"?>'
    definition='<template name="sample"><b @{attributes}>{{ children() }}</b></template>'
    test_file.write_text(declaration+'<zui><sample id="first">A</sample>'+definition+
                         '<sample id="second">B</sample></zui>',"utf8")
    html=z.zionjsParseTemplateFile(b'app/mixed.xml')
    assert html and html.count(b'<b id="first">A</b>')==1 and html.count(b'<b id="second">B</b>')==1
    for invalid in ('<sample/>','<sample id=""/>','<sample id="x"/><sample id="x"/>',
                    '<sample id="zui-okcancelbox"/>','<typo id="test"/>','<defaults/>',definition):
        test_file.write_text(declaration+'<zui>'+definition+invalid+'</zui>',"utf8")
        assert not z.zionjsParseTemplateFile(b'app/mixed.xml'),invalid
    for invalid in ('<zui>'+definition+'</zui><zui/>','<bad>'+definition+'</bad>',
                    '<zui>'+definition.replace('name="sample"','name="wrong"')+'</zui>'):
        test_file.write_text(declaration+invalid,'utf8')
        assert not z.zionjsParseTemplateFile(b'app/mixed.xml'),invalid
    # Only direct template/script bodies are raw. The outer attributes and app XML stay XML.
    raw = declaration + """<zui>
        <!-- <template name="ignored"> -->
        <script for="sample" src="sample.js"/>
        <template name='sample' >
            <b @{root} title="#{title}">{{ if 1 < 2 then }}A &amp; B{{ end }}</b>
            <script>if (a < b && b > 1) run();</script>
            <i>]]></i>
        </template >
        <script for="sample">
            var sentinel = "]]>";
            if (1 < 2 && 2 > 1) ZUI.component("sample", {mount:function () {}});
        </script>
        <template name="other" private="true"><small>OK</small></template>
        <sample id="a" title="x > y &amp; z"/>
    </zui>"""
    test_file.write_text(raw,"utf8")
    html=z.zionjsParseTemplateFile(b'app/mixed.xml')
    assert html,z.zionjsGetLastError()
    for expected in (b'A &amp; B', b'<i>]]></i>', b'if (a < b && b > 1)', b'var sentinel = "]]>";',
                     b'if (1 < 2 && 2 > 1)', b'<script src="components/sample.js"></script>'):
        assert expected in html,expected
    for bad in [raw.replace("</template >", ""), raw.replace("</script>", "", 2),
                raw.replace('id="a"', 'invalid')]:
        test_file.write_text(bad,"utf8")
        assert not z.zionjsParseTemplateFile(b'app/mixed.xml'),bad
    assert not z.zionjsParseTemplate(b'<window><script>if (a < b) go()</script></window>')
    print("Raw ZUT bodies, inline and external scripts, CDATA terminators and XML boundaries passed")
    test_file.unlink()
    print("ZUT root, named templates, forward defaults, duplicate and unknown instance rejection passed")
    # Parent-owned aliases also work for application templates, with no compiler table.
    custom=local/"tools.zut"
    custom.write_text(declaration+"""<zui>
      <template name="tools" children="item:tool"><aside>{{ children() }}</aside></template>
      <template name="tool" private="true"><b>#{title}</b></template>
    </zui>""","utf8")
    sample.write_text('<window><tools><item title="Copy"/></tools></window>',"utf8")
    assert b'<aside><b>Copy</b></aside>' in z.zionjsParseTemplateFile(b'app/mixed.xml')
    for markup in ('<tools><separator/></tools>', '<tool/>'):
        sample.write_text('<window>'+markup+'</window>',"utf8")
        assert not z.zionjsParseTemplateFile(b'app/mixed.xml')
    custom.unlink()
    custom.write_text(declaration+"""<zui>
      <template name="tools">
        <pushbutton command="test" visible="call:allowed">
          <script embed="true">function allowed(dom,data){return data.count < 2;}</script>
          Test
        </pushbutton>
      </template>
    </zui>""","utf8")
    sample.write_text('<window><tools/></window>',"utf8")
    html=z.zionjsParseTemplateFile(b'app/mixed.xml')
    assert html and b'visible-if="call:allowed"' in html and b'<script embed' not in html
    assert b'zui-embed="function allowed(dom,data){return data.count &lt; 2;}"' in html
    custom.unlink()
    # The include edge, not the XML parent or the source node, supplies includedBy.
    chain=local/"outer.zut"
    chain.write_text("""<?xml version="1.0" encoding="UTF-8"?><zui><template name="outer"><div>@{middle}{{ children() }}{{ children("leaf","alternate") }}</div></template>
<template name="middle"><i>#{includedBy}</i>@{leaf}<i>#{includedBy}</i></template>
<template name="leaf"><b>#{includedBy or "none"}</b></template>
<template name="alternate"><u>#{includedBy or "none"}</u></template>
<template name="notice"><small @{attributes}>#{includedBy or "none"}</small></template><notice id="local-notice"/></zui>""","utf8")
    sample.write_text('<window><outer><leaf includedBy="spoof"/></outer></window>',"utf8")
    output=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert output, z.zionjsGetLastError()
    assert b'<div><i>outer</i><b>middle</b><i>outer</i><b>none</b><u>none</u></div>' in output
    assert output.count(b'<small id="local-notice">none</small>')==1
    chain.unlink()
    # Forward references work across files, including several levels of nested tags.
    parent=local/"a-card.zut"
    child=local/"z-actions.zut"
    sample.write_text('<window><a-card id="root" title="A &amp; &quot;B&quot;" value="&lt;pushbutton/&gt;">body</a-card></window>',"utf8")
    parent.write_text("""<?xml version="1.0" encoding="UTF-8"?><zui><template name="a-card"><section @{attributes}>
<z-actions label="Buy #{title}" value="#{value}"/>
<panel id="wrapper"><strong>before</strong><static>{{ children() }}</static>after</panel>
<pushbutton command="next">before@{caption-part}after</pushbutton>
<dropbox><item value="1">A &amp; B</item><item value="2">Second</item></dropbox>
<gridbox><column title="Name" field="name"/><row><cell>One</cell></row></gridbox>
<script>var text = '<pushbutton/>';</script><style>/* <pushbutton/> */</style><!-- <pushbutton/> -->
</section></template></zui>""","utf8")
    child.write_text("""<?xml version="1.0" encoding="UTF-8"?><zui><template name="z-actions">{{ for i=1,2 do }}
<pushbutton if="?{i==1}" command="save" tooltip="#{label}" disabled="?{true}" field="?{false}">#{value}</pushbutton>
{{ end }}</template>
<template name="caption-part"><em>#{includedBy}</em></template></zui>""","utf8")
    out=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert out,z.zionjsGetLastError()
    assert out.count(b'invoke="save"')==1 and out.count(b'id="root"')==1
    assert b'tooltip="Buy A &amp; &quot;B&quot;" disabled invoke="save">&lt;pushbutton/&gt;</button>' in attr_spaces(out),out
    assert b'<strong>before</strong><label class="zui-static">body</label>after' in out
    assert b'invoke="next">before<em>a-card</em>after</button>' in out
    assert b'<option class="zui-dropitem" value="1">A &amp; B</option>' in out
    assert b'<td class="zui-gridcell">One</td>' in out and b'field="name"' in out
    assert b"var text = '<pushbutton/>';" in out and b'/* <pushbutton/> */' in out and b'<!-- <pushbutton/> -->' in out
    for markup,expected in [('<a-card/>',b'dependency cycle'),('<z-actions/>',b'dependency cycle'),
                            ('<pushbutton></static>',b'expected </pushbutton>')]:
        child.write_text('<?xml version="1.0" encoding="UTF-8"?><zui><template name="z-actions">'+markup+'</template></zui>',"utf8")
        assert not z.zionjsParseTemplateFile(b"app/mixed.xml")
        assert expected in z.zionjsGetLastError(),z.zionjsGetLastError()
    parent.unlink()
    child.unlink()
    print("Nested templates: forward references, loop, escaping, scoped children and cycles passed")
    part=local/"badge.zut"
    sample.write_text('<window><badge title="A &amp; B"/></window>',"utf8")
    part.write_text('''<?xml version="1.0" encoding="UTF-8"?><zui><template name="badge">{{ local t={data={1,2}} -- }} ignored
        local v=[=[ } ]=] }}
        <b title="?{title}" if="?{#t.data==2}">#{title}:#{v}</b>
        <input disabled="?{false}" readonly="?{true}" value="?{0}">
        <i if="?{false}">#{missing()}</i>
        <script>const s = `${name}`; var o=ok?{x:1}:{};</script>
        <style>.a{color:red} 0%{opacity:0}</style>
        <button onclick="a=?{x}">#{t.data[1]}</button>
    </template></zui>''',"utf8")
    out=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert out, z.zionjsGetLastError()
    for token in [b'<b title="A &amp; B">A &amp; B: } </b>',b'<input readonly value="0">',
                  b'${name}',b'0%{opacity:0}',b'onclick="a=?{x}"',b'>1</button>']:
        assert token in out, token
    def render_block(body):
        part.write_text('<?xml version="1.0" encoding="UTF-8"?><zui><template name="badge">'+body+'</template></zui>', 'utf8')
        return z.zionjsParseTemplateFile(b'app/mixed.xml')

    # Standalone statement lines do not introduce text around inline markup.
    html=render_block("""<td>
      {{ if title then }}
        <img hidden><span></span>
      {{ end }}
      {{ children() }}
    </td>""")
    assert b'<td><img hidden><span></span></td>' in html, html[:300]
    assert b'<b>Left  Right</b>' in render_block('<b>Left {{ local x=1 }} Right</b>')
    assert b'<div>OK</div>' in render_block("""<div>
        {% if title then %}
            <i if="?{false}"></i>
        {% end %}
        {{ write("OK") }}
    </div>""")
    # Source spacing must not create doubled separators or empty trailing space.
    assert b'<strong>OK</strong>' in render_block('<strong @{attributes}>OK</strong>')
    sample.write_text('<window><badge id="state" class="notice"/></window>', 'utf8')
    assert b'<strong id="state" class="notice" title="OK">' in render_block(
        '<strong @{attributes} title="OK"></strong>')
    assert b'<button type="button" id="state" class="notice">' in render_block(
        '<button type="button" @{attributes}></button>')

    # Both fragments must go through the catalogue. Moving the root fragment
    # to a different private name must leave its output unchanged.
    sample.write_text('<badge id="state" visible="eval:data.a &amp;&amp; data.b" checked="attr:title"/>','utf8')
    output=render_block('<b @{root} @{attributes}>#{used.root and used.attributes}</b>')
    assert output==b'<b checked-if="attr:title" visible-if="eval:data.a &amp;&amp; data.b" id="state">true</b>',output
    alias=local/"bindings.zut"
    alias.write_text((templates/"root.zut").read_text("utf8").replace('name="root"','name="bindings"'),"utf8")
    assert render_block('<b @{bindings} @{attributes}>#{used.bindings and used.attributes}</b>')==output
    alias.unlink()
    assert not render_block('<b @{bindings}></b>')
    sample.write_text('<window><badge id="state" class="notice"/></window>', 'utf8')
    print("Root and attributes: named template lookup, escaping and alias equivalence passed")

    # Delimiter choice does not change scope, escaping or emitted bytes.
    loop = '''{{ local t={n={1,2,3}} }}
{{ for _,n in ipairs(t.n) do }}<b{{ if n%2==1 then }} hidden{{ end }} title="{{ if n>1 then }}x{{ end }}#{n}">#{n}</b>{{ end }}'''
    percent = loop.replace('{{ ', '{% ').replace(' }}',' %}')
    original = render_block(loop)
    assert original and b'<b hidden title="1">1</b><b title="x2">2</b>' in original
    assert render_block(percent)==original, z.zionjsGetLastError()
    assert render_block(percent.replace('{% end %}', '{{ end }}'))==original
    block = '''{% local a="%}"; local b=[=[%}]=] -- %}
    --[=[ %} ]=]
    local value={a={7}} %}{{ if value.a[1]==7 then }}#{a}#{b}{% end %}
    <script>var s="{% skip %}"</script><style>/* {% pass %} */</style>'''
    rendered=render_block(block)
    assert rendered and b'%}%}' in rendered and b'{% skip %}' in rendered and b'{% pass %}' in rendered
    for broken in ('{% local a=1 }}','{{ local b=2 %}', '{% x=3', '{% %}'):
        assert not render_block(broken), broken
    part.unlink()
    print("ZUT expressions, mixed content, local tags and per-directory overrides passed",flush=True)
