"""Exercise Gallery row editing with mouse and keyboard input on a hidden WKE view."""
from devtools import c, create, evaluate, home, json, ptr, pump, replies, w, z

w.wkeFireMouseEvent.argtypes = [ptr, c.c_uint, c.c_int, c.c_int, c.c_uint]
w.wkeSetFocus.argtypes = [ptr]
w.wkeFireKeyDownEvent.argtypes = w.wkeFireKeyUpEvent.argtypes = [ptr, c.c_uint, c.c_uint, c.c_bool]


def check(win, theme):
    view = z.zionjsGetWebView(win)
    w.wkeSetFocus(view)

    def js(expr):
        return evaluate(win, expr)

    def click(selector, double=True):
        box = json.loads(js("JSON.stringify($('" + selector + "')[0].getBoundingClientRect())"))
        x, y = round(box["left"] + 35), round(box["top"] + box["height"] / 2)
        events = [(512, 0), (513, 1), (514, 0)]
        if double:
            events.extend([(515, 1), (514, 0)])
        for msg, flags in events:
            w.wkeFireMouseEvent(view, msg, x, y, flags)
        pump()

    def key(code):
        w.wkeFireKeyDownEvent(view, code, 0, False)
        w.wkeFireKeyUpEvent(view, code, 0, False)
        pump()

    if theme != "win98":
        js("ZionDevTools.theme('" + theme + "')")
        pump()
        assert js("$('body').hasClass('" + theme + "')") == "true"
    state = "#jobs tbody [field=state]"
    name = "#jobs tbody [field=file]"
    click(state)
    assert js("String(getSelection())") == ""
    assert js("$('.zui-inline-editor').length") == "0"
    click(name)
    assert js("document.activeElement.id") == "row-editor"
    assert js("$('#row-editor').val()") == "Cover.png"
    js("$('#row-editor').val('New.png')")
    key(13)
    assert js("$('#jobs tbody tr:first [field=file] span').text()") == "New.png"
    assert js("$('#jobs tbody tr:first img:visible').length") == "1"
    click(name)
    js("$('#row-editor').val('Discard.png')")
    key(27)
    assert js("$('#jobs tbody tr:first [field=file] span').text()") == "New.png"
    click("#folders button")
    assert js("document.activeElement.id") == "row-editor"
    js("$('#row-editor').val('Projects')")
    click(state, False)
    assert js("$('#folders button:first').text()") == "Projects"
    assert js("$('#preview').text()") == "Projects"
    assert js("$('.zui-inline-editor').length") == "0"
    click("#jobs tbody button", False)
    assert js("$('#jobs tbody tr:first [field=file] span').text()") == "New.png"
    assert js("$('#events').text().match(/(gridbox|listbox)\\.edit/g).length") == "2"
    print(theme, "selection, Enter, Esc, blur, icon and redraw passed")


if __name__ == "__main__":
    z.zionjsEnableDevTools(1)
    z.zionjsLoadTranslateTable(str(home / "tests/en_US.xml").encode())
    replies[b"host.info"] = c.create_string_buffer(b'{"answer":42,"pid":1,"cache":"memory"}')
    for theme in ("win98", "winxp", "modern"):
        win = create(home / "tests/gallary.xml")
        try:
            pump()
            check(win, theme)
        finally:
            z.zionjsDestroyWindow(win)
