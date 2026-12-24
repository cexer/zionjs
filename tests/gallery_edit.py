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

    def click(selector, double=True, offset=35):
        box = json.loads(js("JSON.stringify($('" + selector + "')[0].getBoundingClientRect())"))
        x, y = round(box["left"] + offset), round(box["top"] + box["height"] / 2)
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
    # The modal can intercept input even when its backdrop is transparent.
    js("$('#ask').messagebox.show('Backdrop check')")
    assert js("""(function () {
        var mask=$('#ask')[0], rect=mask.getBoundingClientRect();
        var color=getComputedStyle(mask,null).backgroundColor;
        var alpha=parseFloat(color.split(',')[3]);
        return alpha>0 && alpha<1 && rect.left===0 && rect.top===0 &&
            rect.width===innerWidth && rect.height===innerHeight;
    })()""")=="true",theme
    js("$('#ask').messagebox.dismiss()")
    assert js("$('#ask').is('[hidden]')")=="true"
    assert js("$('#tabs').attr('orientation')") == "vertical"
    assert js("$('#tabs .selected').outerHeight()") == "30"
    assert js("$('#tabs .selected').css('background-image')") == "none"
    assert js("$('#tabs .selected').css('margin-top')") == "0px"
    assert js("$('#jobs').attr('density')") == "compact"
    assert js("$('#jobs tbody img:first').attr('src').indexOf('data:image')") == "0"
    assert js("$('#folders button').length") == "5"
    js("$('#actions')[0].click()")
    assert js("$('#menu button').length") == "3"
    js("$menubox('#menu').close()")
    js("$('#filter').val('gridbox').trigger('input')")
    assert js("$('#tabs button:not([hidden])').length") == "1"
    js("$('#clear-filter')[0].click()")
    assert js("$('#tabs button[hidden]').length") == "0"
    # WKE can select a word in the next read-only editor when the label is hit.
    click("#folders button", False)
    for selector in ("#notify + span", "#notify"):
        before = js("$('#notify').prop('checked')")
        click(selector, False, 5)
        assert js("$('#notify').prop('checked')") != before
        assert js("getSelection().isCollapsed") == "true"
        click(selector, True, 5)
        assert js("$('#notify').prop('checked')") != before
        assert js("getSelection().isCollapsed") == "true"
    click("#preview", True, 12)
    assert js("$('#preview')[0].contains(getSelection().anchorNode) && !!String(getSelection())") == "true"
    js("getSelection().removeAllRanges()")
    state = "#jobs tbody [field=state]"
    name = "#jobs tbody [field=file]"
    click(state)
    assert js("$('#events').text().indexOf('1 / state / Cover.png') >= 0") == "true"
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
    js("$('#tab-sample-segment')[0].click()")
    assert js("$('#segValue').text()") == "alpha"
    js("$('#segDemo [invoke=beta]')[0].click()")
    assert js("$('#segValue').text()") == "beta"
    js("$('#tab-sample-toolbar')[0].click()")
    assert js("$('#toolNote').offset().left > $('#toolA').offset().left + $('#toolA').width()") == "true"
    js("$('#tab-sample-tip')[0].click(); $('#tipBtn')[0].click()")
    assert js("$('.zui-tip:visible').text().trim()") == "Tip body text"
    js("ZUI.tip.hide()")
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
