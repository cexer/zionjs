"""Exercise the real release compiler in smoke.py's temporary SDK."""
def verify(z, home):
    def parse(source, *expected):
        data=z.zionjsParseTemplate(source.encode("utf8"))
        if not expected:
            assert data is None and z.zionjsGetLastError(), source
            return
        assert data, (source,z.zionjsGetLastError())
        for token in expected:
            assert token.encode() in data, (source,token,data)

    parse('<div>A &amp; B <strong>bold</strong> <em>C</em>!<pushbutton>Go</pushbutton></div>',
          'A &amp; B <strong>bold</strong> <em>C</em>!<button type="button">Go</button>')
    parse('<svg viewBox="0 0 2 2"><image href="a.png"/></svg>', 'viewBox="0 0 2 2"', '<image href="a.png"></image>')
    parse('<dropbox><item value="zh" selected="true">中文</item><option value="en">EN</option></dropbox>',
          '<option value="zh" selected>中文</option><option value="en">EN</option>')
    parse('<gridbox><column title="File"/><row><cell>A &amp; B</cell></row></gridbox>',
          '<tbody><tr><td>A &amp; B</td></tr></tbody>')
    parse('<menubox><item label="Run" command="run"/><separator/><item label="Exit" command="exit"/></menubox>',
          'Run</span>', '</button><hr><button', 'Exit</span>')
    parse('<imagebox src="logo.png" alt="Logo"/>','<img src="logo.png" alt="Logo">')
    parse('<editbox readonly="true"/>','type="text" readonly')
    parse('<editbox multiline="true">A &amp; B</editbox>','<textarea>A &amp; B</textarea>')
    parse('<editbox multiline="true" readonly="true">Log</editbox>','aria-readonly="true"', '>Log</pre>')
    for bad in ('<item/>','<tab/>','<titlebar/>','<cell/>','<row/>','<separator/>',
                '<gridbox><cell/></gridbox>', '<listbox><column/></listbox>',
                '<menubox><div/></menubox>','<dropbox><separator/></dropbox>'):
        parse(bad)

    # Reject the prefix at the XML boundary, even inside native subtrees.
    for file in (home/"zionjs/components").glob("*.zut"):
        parse("<zui-"+file.stem+"/>")
    for bad in ("<window><div><zui-label/></div></window>",
                "<listbox><zui-listitem/></listbox>",
                "<gridbox><zui-column/></gridbox>",
                "<menubox><zui-menuitem/></menubox>",
                "<tabstrip><zui-tab/></tabstrip>",
                "<svg><zui-image/></svg>", "<html:zui-button/>"):
        parse(bad)

    local=home/"app/components"
    local.mkdir()
    sample=home/"app/mixed.xml"
    sample.write_text('<window><select name="id"><option>One</option></select><html:select id="original"/></window>',"utf8")
    override=local/"select.zut"
    template='<select override="true"><template><![CDATA[<section><select @{attributes}>{{ children() }}</select></section>]]></template></select>'
    override.write_text(template.replace(' override="true"',''),"utf8")
    assert not z.zionjsParseTemplateFile(b"app/mixed.xml")
    override.write_text(template,"utf8")
    output=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert output and b'<section><select name="id"><option>One</option></select></section><select id="original"></select>' in output, z.zionjsGetLastError()
    parse('<select name="raw"/>','<select name="raw"></select>')
    override.unlink()
    part=local/"badge.zut"
    sample.write_text('<window><badge title="A &amp; B"/></window>',"utf8")
    part.write_text('''<badge><template><![CDATA[{{ local t={data={1,2}} -- }} ignored
        local v=[=[ } ]=] }}
        <b title="?{title}" if="?{#t.data==2}">#{title}:#{v}</b>
        <input disabled="?{false}" readonly="?{true}" value="?{0}">
        <i if="?{false}">#{missing()}</i>
        <script>const s = `${name}`; var o=ok?{x:1}:{};</script>
        <style>.a{color:red} 0%{opacity:0}</style>
        <button onclick="a=?{x}">#{t.data[1]}</button>
    ]]></template></badge>''',"utf8")
    out=z.zionjsParseTemplateFile(b"app/mixed.xml")
    assert out, z.zionjsGetLastError()
    for token in [b'<b title="A &amp; B">A &amp; B: } </b>',b'<input readonly value="0">',
                  b'${name}',b'0%{opacity:0}',b'onclick="a=?{x}"',b'>1</button>']:
        assert token in out, token
    def render_block(body):
        part.write_text('<badge><template><![CDATA['+body+']]></template></badge>', 'utf8')
        return z.zionjsParseTemplateFile(b'app/mixed.xml')

    # Source spacing must not create doubled separators or empty trailing space.
    assert b'<strong>OK</strong>' in render_block('<strong @{attributes}>OK</strong>')
    sample.write_text('<window><badge id="state" class="notice"/></window>', 'utf8')
    assert b'<strong id="state" class="notice" title="OK">' in render_block(
        '<strong @{attributes} title="OK"></strong>')
    assert b'<button type="button" id="state" class="notice">' in render_block(
        '<button type="button" @{attributes}></button>')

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
