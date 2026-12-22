#include "base/error.h"
#include "../zdevtools/debug_load.h"
#include "base/json.h"
#include <climits>
#include "base/log.h"
#include "window.h"
#include "wke.h"
#include "zionjs.h"
#include <windowsx.h>
#include <wincrypt.h>
#include <objbase.h>
#include <gdiplus.h>
#include <algorithm>
#include <vector>
#include <cstdio>

namespace {
#define WKE_SYMBOLS(X) \
    X(wkeInitialize) X(wkeFinalize) X(wkeCreateWebView) X(wkeDestroyWebView) \
    X(wkeOnURLChanged) X(wkeGetStringW) X(wkeLoadHTML) X(wkeStopLoading) \
    X(wkeIsLoadingFailed) X(wkeIsDocumentReady) X(wkeGlobalExec) \
    X(wkeResize) X(wkeSetTransparent) X(wkeIsDirty) X(wkeOnRepaintRequested) X(wkeRepaintIfNeeded) X(wkeGetViewDC) X(wkeSetZoomFactor) \
    X(wkeSetFocus) X(wkeKillFocus) X(wkeEditorPaste) X(wkeFireMouseEvent) X(wkeFireContextMenuEvent) X(wkeFireMouseWheelEvent) \
    X(wkeFireKeyDownEvent) X(wkeFireKeyUpEvent) X(wkeFireKeyPressEvent) \
    X(wkeJSGetWebView) X(wkeJSGlobalObject) X(wkeJSBindFunction) X(wkeJSParamCount) \
    X(wkeJSParamType) X(wkeJSParam) X(wkeJSToTempString) X(wkeJSString) X(wkeJSGetGlobal) \
    X(wkeJSIsFunction) X(wkeJSCallGlobal) X(wkeJSIsTrue)

struct Api
{
#define DECLARE_API(f) decltype(&::f) f = nullptr;
    WKE_SYMBOLS(DECLARE_API)
#undef DECLARE_API
    HMODULE dll = nullptr;
    void load(const std::wstring& path)
    {
        dll = LoadLibraryExW(path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll) throw ZionJSError("Cannot load wke.dll or its dependencies. Win32 error " + std::to_string(GetLastError()));
#define LOAD_API(f) f = reinterpret_cast<decltype(f)>(GetProcAddress(dll, #f)); \
        if (!f) { throw ZionJSError("Missing WKE export: " #f); }
        WKE_SYMBOLS(LOAD_API)
#undef LOAD_API
        // WKE threads can still return into the DLL after wkeFinalize.
        // Keep its code mapped until process exit, even after the host releases it.
        HMODULE pinned = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                reinterpret_cast<LPCWSTR>(dll), &pinned))
            throw ZionJSError("Cannot pin wke.dll");
    }
    ~Api() { if (dll) FreeLibrary(dll); }
};
#undef WKE_SYMBOLS
constexpr wchar_t hostClass[] = L"ZionJSWkeHost";
constexpr UINT timer = 1;
constexpr UINT requestMove = WM_APP + 0x375;
constexpr UINT requestSize = WM_APP + 0x376;
constexpr UINT requestShow = WM_APP + 0x377;
constexpr UINT requestTop = WM_APP + 0x378;
constexpr UINT dispatchPending = WM_APP + 0x374;
}

struct ZionJSWkeHost::State
{
    static std::vector<State*> windows;
    Api api;
    HWND window = nullptr;
    wkeWebView* view = nullptr;
    ZionJSWindow* debugTarget = nullptr;
    Dispatch dispatch;
    decltype(&wkeRunJS) runScript=nullptr;
    ZionJSHostConfig config;
    std::string token;
    std::string reloadHtml;
    bool closed = false, requested = false, registered = false;
    bool trusted = false, blocked = false, ready = false;
    int initialShow = SW_SHOW;
    HICON icon = nullptr;

    void setIcon(HICON next) {
        HICON previous = icon;
        icon = next;
        SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
        SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        if (previous && previous != icon) DestroyIcon(previous);
    }

    // JS supplies the same PNG data URL as the title bar. No arbitrary file reads.
    bool updateIcon(const char* value) {
        if (!value) return false;
        if (!*value) { setIcon(nullptr); return true; }
        constexpr char prefix[] = "data:image/png;base64,";
        if (strncmp(value,prefix,sizeof(prefix)-1)) return false;
        auto data = value + sizeof(prefix)-1;
        if (strlen(data) > 1400000) return false;
        DWORD length = 0;
        if (!CryptStringToBinaryA(data,0,CRYPT_STRING_BASE64,nullptr,&length,nullptr,nullptr)
            || length < 24 || length > 1024*1024) return false;
        std::vector<BYTE> bytes(length);
        if (!CryptStringToBinaryA(data,0,CRYPT_STRING_BASE64,bytes.data(),&length,nullptr,nullptr)
            || memcmp(bytes.data(),"\x89PNG\r\n\x1a\n",8)) return false;
        for (int i : {16,20}) {
            if (bytes[i] || bytes[i+1] || bytes[i+2]*256 + bytes[i+3] > 1024) return false;
        }
        IStream* stream = nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))) return false;
        HICON next = nullptr;
        LARGE_INTEGER start{};
        ULONG_PTR token{};
        Gdiplus::GdiplusStartupInput input;
        if (SUCCEEDED(stream->Write(bytes.data(),length,nullptr)) && SUCCEEDED(stream->Seek(start,STREAM_SEEK_SET,nullptr))
            && Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok) {
            { Gdiplus::Bitmap image(stream);
              if (image.GetLastStatus()==Gdiplus::Ok) image.GetHICON(&next); }
            Gdiplus::GdiplusShutdown(token);
        }
        stream->Release();
        if (!next) return false;
        setIcon(next);
        return true;
    }

    bool command(const std::string& method,const std::string& args) {
        auto input = ZJsonOwned::parse(args);
        if (method=="window.icon") return updateIcon(input.stringValue("icon"));
        if (method=="window.show" || method=="window.hide") {
            int show = SW_HIDE;
            if (method=="window.show") {
                auto mode = input.stringValue("state");
                if (!mode) return false;
                if (!strcmp(mode,"normal")) show = SW_SHOWNORMAL;
                else if (!strcmp(mode,"minimize") && config.minimize) show = SW_SHOWMINIMIZED;
                else if (!strcmp(mode,"maximize") && config.maximize) show = SW_SHOWMAXIMIZED;
                else return false;
            }
            if (!ready) { requested = show != SW_HIDE; initialShow = show; return true; }
            return PostMessageW(window,requestShow,show,0)!=FALSE;
        }
        if (method=="window.ontop") {
            int flag=input.intValue("enabled",-1);
            return (flag==0 || flag==1) && PostMessageW(window,requestTop,flag,0);
        }
        if (method=="window.move") {
            int x=input.intValue("x",INT_MIN), y=input.intValue("y",INT_MIN);
            return x!=INT_MIN && y!=INT_MIN && PostMessageW(window,requestMove,x,y);
        }
        int w=input.intValue("width",0), h=input.intValue("height",0);
        if (w<=0 || h<=0 || w>32767 || h>32767) return false;
        w=std::max(config.minWidth,w);
        h=std::max(config.minHeight,h);
        if (config.maxWidth) { w=std::min(config.maxWidth,w); h=std::min(config.maxHeight,h); }
        return PostMessageW(window,requestSize,w,h)!=FALSE;
    }
    int captionBottom = 0, buttonsLeft = 0;
    bool wantsAlpha = false, layered = false;
    bool inCall = false, pumping = false, wakePosted = false;
    bool trackingMouse = false, releasingLeft = false, pasteRequested = false;
    int width = 0, height = 0;
    std::vector<std::pair<std::string, std::string>> pending;

    ~State()
    {
        trusted = false;
        if (window) KillTimer(window, timer);
        if (view)
        {
            api.wkeOnRepaintRequested(view, nullptr, nullptr);
            api.wkeOnURLChanged(view, nullptr, nullptr);
            api.wkeDestroyWebView(view);
            view = nullptr;
        }
        if (window) DestroyWindow(window);
        if (icon) DestroyIcon(icon);
        if (registered) {
            windows.erase(std::find(windows.begin(),windows.end(),this));
            if (windows.empty()) {
                UnregisterClassW(hostClass,GetModuleHandleW(nullptr));
                api.wkeFinalize();
                ZIONJS_INFO("WKE shutdown complete");
            }
        }
    }

    static void WKE_CALL urlChanged(wkeWebView* view, void* client, const wkeString* url)
    {
        auto it = std::find_if(windows.begin(), windows.end(),
            [client,view](State* state) { return state == client && state->view == view; });
        if (it == windows.end()) return;
        auto& self = **it;
        const wchar_t* value = self.api.wkeGetStringW(url);
        // cexer/wke gives the initial substitute document a fixed file URL.
        if (!self.blocked && !self.trusted && value && !wcscmp(value,L"file:///dummy"))
        {
            self.trusted = true;
            ZIONJS_DEBUG("WKE document committed hwnd=%p",self.window);

            return;
        }
        // The URL callback reports commits. Revoke before the new document runs.
        ZIONJS_ERROR("WKE unexpected navigation; bridge revoked hwnd=%p", self.window);
        self.blocked = true;
        self.ready = self.trusted = false;
        self.pending.clear();

        InvalidateRect(self.window, nullptr, TRUE);
    }

    static wkeJSValue JS_CALL call(wkeJSState* es)
    {
        if (windows.empty()) return 0;
        auto view = windows.front()->api.wkeJSGetWebView(es);
        auto it = std::find_if(windows.begin(), windows.end(),
            [view](State* state) { return state->view == view; });
        if (it == windows.end()) return windows.front()->api.wkeJSString(es, "{}");
        auto& self = **it;
        auto& a = self.api;
        if (!self.trusted || self.inCall || self.closed
            || a.wkeJSGlobalObject(es) != a.wkeJSGlobalObject(a.wkeGlobalExec(self.view))
            || a.wkeJSParamCount(es) != 3 || a.wkeJSParamType(es, 0) != JSTYPE_STRING
            || a.wkeJSParamType(es, 1) != JSTYPE_STRING || a.wkeJSParamType(es, 2) != JSTYPE_STRING
            || self.token != a.wkeJSToTempString(es, a.wkeJSParam(es, 0))) {
            ZIONJS_WARNING("WKE rejected bridge call hwnd=%p", self.window);
            return a.wkeJSString(es, "{\"ok\":false}");
        }
        try {
            std::string method = a.wkeJSToTempString(es, a.wkeJSParam(es, 1));
            std::string args = a.wkeJSToTempString(es, a.wkeJSParam(es, 2));
            if (method == "editorPaste") {
                self.pasteRequested = self.releasingLeft;
                return a.wkeJSString(es, self.pasteRequested ? "{\"ok\":true}" : "{\"ok\":false}");
            }
            if (method=="window.icon" || method=="window.move" || method=="window.resize" ||
                method=="window.show" || method=="window.hide" || method=="window.ontop")
                return a.wkeJSString(es,self.command(method,args) ? "true" : "false");
            if (method == "getWindowState")
                return a.wkeJSString(es, IsZoomed(self.window) ? "{\"maximized\":true}" : "{\"maximized\":false}");
            if (method == "window.frame") {
                int bottom=0,left=0,radius=0;
                if (sscanf_s(args.c_str(),"[%d,%d,%d]",&bottom,&left,&radius)>=2 && bottom>=0 && left>=0) {
                    self.captionBottom=bottom;
                    self.buttonsLeft=left;
                    if (self.wantsAlpha != (radius > 0)) {
                        self.wantsAlpha = radius > 0;
                        InvalidateRect(self.window, nullptr, FALSE);
                    }
                }
                return a.wkeJSString(es, "{\"ok\":true}");
            }
            if (method == "window.close" || method == "window.minimize" || method == "window.toggleMaximize") {
                auto cmd = method == "window.close" ? SC_CLOSE : method == "window.minimize" ?
                    SC_MINIMIZE : IsZoomed(self.window) ? SC_RESTORE : SC_MAXIMIZE;
                PostMessageW(self.window, WM_SYSCOMMAND, cmd, 0);
                return a.wkeJSString(es, "{\"ok\":true}");
            }
            self.inCall = true;
            auto result = self.dispatch(method, args);
            self.inCall = false;
            self.wake();
            return a.wkeJSString(es, result.c_str());
        } catch (...) {
            self.inCall = false;
            self.wake();
            ZIONJS_ERROR("Native callback failed hwnd=%p", self.window);
            return a.wkeJSString(es, "{\"ok\":false,\"error\":\"native callback failed\"}");
        }
    }

    // WKE can invalidate during style/layout or a timer on its own hidden HWND.
    // Request a coalesced paint, never call back into WebKit from this signal.
    static void WKE_CALL repaintRequested(wkeWebView* v, void* opaque)
    {
        auto& self = *static_cast<State*>(opaque);
        if (self.view == v && self.window && !self.closed && !self.blocked &&
            IsWindowVisible(self.window) && !IsIconic(self.window))
            InvalidateRect(self.window, nullptr, FALSE);
    }

    void wake()
    {
        if (ready && !closed && !blocked && !inCall && !pumping && !wakePosted && !pending.empty())
            wakePosted = PostMessageW(window, dispatchPending, 0, 0) != FALSE;
    }

    void tick()
    {
        // ZionJSRun dispatches the thread's WebKit TimerWindow messages.
        // wkeUpdate would additionally look up an unscoped TimerWindow by class.
        if (blocked || api.wkeIsLoadingFailed(view))
        {
            blocked = true;
            trusted = ready = false;
            KillTimer(window, timer);
            api.wkeStopLoading(view);
            SetWindowTextW(window, L"ZionJS - WKE load failed");
            InvalidateRect(window, nullptr, TRUE);

            return;
        }
        if (!trusted) return;
        if (!ready && api.wkeIsDocumentReady(view))
        {
            auto es = api.wkeGlobalExec(view);
            ready = api.wkeJSIsTrue(es,api.wkeJSGetGlobal(es, "__zionjsReady"));
            if (ready) {
                ZIONJS_INFO("WKE document ready hwnd=%p",window);
                // Poll only as a recovery path after initial readiness.
                SetTimer(window, timer, 250, nullptr);
            }
            if (ready && requested && !closed) ShowWindow(window, initialShow);
        }
        if (ready && !pending.empty())
        {
            decltype(pending) batch;
            batch.swap(pending);
            for (const auto& item : batch)
            {
                if (!trusted || closed) break;
                auto es = api.wkeGlobalExec(view);
                auto fn = api.wkeJSGetGlobal(es, "__zionjsEvent");
                if (!api.wkeJSIsFunction(es,fn)) {
                    ZIONJS_WARNING("No JS event dispatcher hwnd=%p",window);
                    continue;
                }
                ZIONJS_DEBUG("Dispatch event hwnd=%p event=%s bytes=%zu",window,item.first.c_str(),item.second.size());
                wkeJSValue args[] = {api.wkeJSString(es,item.first.c_str()), api.wkeJSString(es,item.second.c_str())};
                api.wkeJSCallGlobal(es, fn, args, 2);
            }
        }
        if (IsWindowVisible(window) && !IsIconic(window) && api.wkeIsDirty(view))
            InvalidateRect(window, nullptr, FALSE);
    }

    // Change the backing store outside JS callbacks. WKE owns a premultiplied
    // BGRA DIB, so the compositor can consume it without a second pixel copy.
    void syncLayer()
    {
        if (layered == wantsAlpha) return;
        LONG_PTR style = GetWindowLongPtrW(window, GWL_EXSTYLE);
        SetLastError(0);
        if (!SetWindowLongPtrW(window, GWL_EXSTYLE,
                wantsAlpha ? style | WS_EX_LAYERED : style & ~WS_EX_LAYERED) && GetLastError()) {
            ZIONJS_ERROR("Cannot change window composition: %lu",GetLastError());
            return;
        }
        layered = wantsAlpha;
        api.wkeSetTransparent(view, layered);
        InvalidateRect(window, nullptr, FALSE);
    }

    void resize()
    {
        RECT r{};
        GetClientRect(window, &r);
        if (r.right <= 0 || r.bottom <= 0 || (width == r.right && height == r.bottom)) return;
        width = r.right;
        height = r.bottom;
        api.wkeResize(view, width, height);
        InvalidateRect(window, nullptr, FALSE);
    }

    void paint()
    {
        if (trusted) syncLayer();
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        // WKE owns a persistent memory DC. Blit the invalid portion directly
        // rather than copying a full DIB into a second host-side buffer.
        if (trusted && width && height)
        {
            api.wkeRepaintIfNeeded(view);
            HDC source = static_cast<HDC>(api.wkeGetViewDC(view));
            const RECT& r = ps.rcPaint;
            if (source && layered && !IsIconic(window)) {
                RECT rect{};
                GetWindowRect(window, &rect);
                POINT dest{rect.left, rect.top}, origin{};
                SIZE extent{width,height};
                BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
                if (!UpdateLayeredWindow(window, nullptr, &dest, &extent, source,
                        &origin, 0, &blend, ULW_ALPHA))
                    ZIONJS_ERROR("UpdateLayeredWindow failed: %lu",GetLastError());
            } else if (source && !IsRectEmpty(&r))
                BitBlt(dc, r.left, r.top, r.right-r.left, r.bottom-r.top,
                       source, r.left, r.top, SRCCOPY);
        }
        else FillRect(dc, &ps.rcPaint, GetSysColorBrush(COLOR_WINDOW));
        EndPaint(window, &ps);
    }

    // The page draws the entire frame. Win32 still handles snap, native drag,
    // double-click maximize and the eight resize directions.
    LRESULT hitTest(HWND hwnd, LPARAM lp) const
    {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        RECT r{};
        ScreenToClient(hwnd, &pt);
        GetClientRect(hwnd, &r);
        const UINT dpi = GetDpiForWindow(hwnd);
        auto px = [dpi](int value) { return MulDiv(value, dpi, 96); };
        if (config.resizable && !IsZoomed(hwnd))
        {
            const int edge = px(4);
            const bool left = pt.x < edge, right = pt.x >= r.right - edge;
            if (pt.y < edge) return left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
            if (pt.y >= r.bottom - edge) return left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
            if (left || right) return left ? HTLEFT : HTRIGHT;
        }
        if (config.draggable && pt.y < px(captionBottom) && pt.x < px(buttonsLeft))
            return HTCAPTION;
        return HTCLIENT;
    }

    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto self = reinterpret_cast<State*>(GetWindowLongPtrW(h, GWLP_USERDATA));
        if (msg == WM_NCCREATE)
        {
            self = static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            self->window = h;
            SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        if (msg == WM_NCCALCSIZE) return 0;
        if (msg == WM_NCHITTEST && self) return self->hitTest(h, lp);
        if (msg == WM_NCACTIVATE) return DefWindowProcW(h, msg, wp, -1);
        if (self && msg == WM_NCDESTROY) {
            self->closed=true;
            self->window=nullptr;
            SetWindowLongPtrW(h,GWLP_USERDATA,0);
        }
        if (self && msg == WM_CLOSE) {
            ZIONJS_DEBUG("WM_CLOSE hwnd=%p",h);
            self->closed=true;
            return 0;
        }
        if (self && msg == dispatchPending) {
            self->wakePosted = false;
            if (self->inCall || self->pumping || self->pending.empty()) return 0;
        }
        if (!self || !self->view || self->inCall)
            return DefWindowProcW(h, msg, wp, lp);
        auto& a = self->api;
        auto v = self->view;
        switch (msg)
        {
        case requestMove:
            SetWindowPos(h,nullptr,static_cast<int>(wp),static_cast<int>(lp),0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
            return 0;
        case requestSize: {
            int dpi = GetDpiForWindow(h);
            SetWindowPos(h,nullptr,0,0,MulDiv(static_cast<int>(wp),dpi,96),MulDiv(static_cast<int>(lp),dpi,96),
                         SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
            return 0;
        }
        case requestShow:
            ShowWindow(h,static_cast<int>(wp));
            return 0;
        case requestTop:
            SetWindowPos(h,wp?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
            return 0;
        case WM_NCLBUTTONDBLCLK:
            if (wp==HTCAPTION && !self->config.maximize) return 0;
            break;
        case WM_SYSCOMMAND:
            if (((wp&0xfff0)==SC_MOVE && !self->config.draggable) ||
                ((wp&0xfff0)==SC_SIZE && !self->config.resizable) ||
                ((wp&0xfff0)==SC_MAXIMIZE && !self->config.maximize) ||
                ((wp&0xfff0)==SC_MINIMIZE && !self->config.minimize)) return 0;
            break;
        case WM_GETMINMAXINFO:
        {
            auto mm = reinterpret_cast<MINMAXINFO*>(lp);
            auto dpi = GetDpiForWindow(h);
            mm->ptMinTrackSize = { MulDiv(self->config.minWidth, dpi, 96), MulDiv(self->config.minHeight, dpi, 96) };
            MONITORINFO mi{sizeof(MONITORINFO)};
            if (GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi))
            {
                mm->ptMaxPosition = {mi.rcWork.left-mi.rcMonitor.left, mi.rcWork.top-mi.rcMonitor.top};
                mm->ptMaxSize = {mi.rcWork.right-mi.rcWork.left, mi.rcWork.bottom-mi.rcWork.top};
            }
            if (self->config.maxWidth) {
                mm->ptMaxTrackSize = { MulDiv(self->config.maxWidth,dpi,96), MulDiv(self->config.maxHeight,dpi,96) };
                mm->ptMaxSize.x = std::min(mm->ptMaxSize.x,mm->ptMaxTrackSize.x);
                mm->ptMaxSize.y = std::min(mm->ptMaxSize.y,mm->ptMaxTrackSize.y);
            }
        }
            return 0;
        case dispatchPending:
        case WM_TIMER:
            if ((msg == dispatchPending || wp == timer) && !self->pumping && !self->closed)
            {
                self->pumping = true;
                self->tick();
                self->pumping = false;
                self->wake();
            }
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PRINT:
        case WM_PRINTCLIENT:
            if (self->layered && self->trusted) {
                HDC source = static_cast<HDC>(a.wkeGetViewDC(v));
                if (source) BitBlt(reinterpret_cast<HDC>(wp),0,0,self->width,self->height,source,0,0,SRCCOPY);
                return 0;
            }
            break;
        case WM_PAINT: self->paint(); return 0;
        case WM_SIZE: if (wp != SIZE_MINIMIZED) self->resize(); return 0;
        case WM_DPICHANGED:
        {
            auto r = reinterpret_cast<RECT*>(lp);
            a.wkeSetZoomFactor(v, LOWORD(wp) / 96.f);
            SetWindowPos(h, nullptr, r->left, r->top, r->right-r->left, r->bottom-r->top,
                SWP_NOACTIVATE | SWP_NOZORDER);
            return 0;
        }
        case WM_SETFOCUS: a.wkeSetFocus(v); return 0;
        case WM_KILLFOCUS: a.wkeKillFocus(v); return 0;
        case WM_MOUSEMOVE:
            if (!self->trackingMouse)
            {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
                self->trackingMouse = TrackMouseEvent(&track) != FALSE;
            }
            break;
        case WM_MOUSELEAVE:
            self->trackingMouse = false;
            a.wkeFireMouseEvent(v, WM_MOUSELEAVE, 0, 0, 0);
            return 0;
        case WM_MOUSEWHEEL:
        {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &pt);
            a.wkeFireMouseWheelEvent(v, pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wp), LOWORD(wp));
            return 0;
        }
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK:
            SetFocus(h);
            SetCapture(h);
            break;
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
            if (GetCapture() == h) ReleaseCapture();
            break;
        case WM_KEYDOWN: case WM_SYSKEYDOWN:
            if (self->debugTarget && wp=='R' && (GetKeyState(VK_CONTROL)&0x8000) &&
                !(GetKeyState(VK_SHIFT)&0x8000) && !(GetKeyState(VK_MENU)&0x8000) &&
                !(lp & (1L<<30)) && self->debugTarget->requestDevReload()) return 0;
            if (self->debugTarget && wp==VK_F12) {
                if (!(lp & (1L<<30))) zionjsOpenDevTools(self->debugTarget);
                return 0;
            }
            if (wp != VK_F4 && a.wkeFireKeyDownEvent(v, UINT(wp), HIWORD(lp), msg == WM_SYSKEYDOWN)) return 0;
            break;
        case WM_KEYUP: case WM_SYSKEYUP:
            if (self->debugTarget && wp==VK_F12) return 0;
            if (a.wkeFireKeyUpEvent(v, UINT(wp), HIWORD(lp), msg == WM_SYSKEYUP)) return 0;
            break;
        case WM_CHAR: case WM_SYSCHAR:
            if (a.wkeFireKeyPressEvent(v, UINT(wp), HIWORD(lp), msg == WM_SYSCHAR)) return 0;
            break;
        }
        if (msg >= WM_MOUSEMOVE && msg <= WM_MBUTTONDBLCLK)
        {
            self->releasingLeft = msg == WM_LBUTTONUP;
            a.wkeFireMouseEvent(v, msg, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), UINT(wp));
            self->releasingLeft = false;
            if (self->pasteRequested)
            {
                self->pasteRequested = false;
                if (self->trusted && GetFocus() == h) a.wkeEditorPaste(v);
            }
            // WKE exposes contextmenu separately from mouse press/release.
            if (msg == WM_RBUTTONUP)
                a.wkeFireContextMenuEvent(v, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), UINT(wp));
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

std::vector<ZionJSWkeHost::State*> ZionJSWkeHost::State::windows;
ZionJSWkeHost::ZionJSWkeHost() : s(new State) {}
ZionJSWkeHost::~ZionJSWkeHost() = default;

static bool prepareHtml(std::string& html,std::string& token)
{
    // wkeJSBindFunction is process-wide. Only this main document receives the
    // per-load capability. A new frame/global cannot invoke the dispatcher.
    GUID id{};
    wchar_t guid[40];
    auto head = html.find("<head>");
    if (head == std::string::npos || FAILED(CoCreateGuid(&id))
        || !StringFromGUID2(id, guid, _countof(guid))) return false;
    for (auto c = guid; *c; ++c) token.push_back(static_cast<char>(*c));
    html.insert(head + 6,
        "<script>(function(send,key){"
        "window.wkeCallNative=function(name,json){return send(key,name,json);};"
        "document.addEventListener('click',function(e){"
        "for(var n=e.target;n;n=n.parentNode)if(n.tagName==='A'){e.preventDefault();break;}},true);"
        "document.addEventListener('submit',function(e){e.preventDefault();},true);"
        "window.open=function(){return null;};"
        "var tag=document.getElementsByTagName('script')[0];tag.parentNode.removeChild(tag);"
        "})(window.__zionjsDispatch,'" + token + "');</script>");
    return true;
}

bool ZionJSWkeHost::canReload() const {
    return s->debugTarget && s->trusted && s->ready && !s->closed && !s->blocked && !s->inCall && !s->pumping;
}

void ZionJSWkeHost::prepareReload(std::string& html) {
    std::string token;
    if (!prepareHtml(html,token)) throw ZionJSError("Cannot initialize reload");
    auto load=ZionJSLoadScope::current;
    if (load && !load->prepare(load->context,s->view,s->window,debugTarget->luaState(),html.c_str()))
        throw ZionJSError("Reload breakpoint setup failed");
    s->reloadHtml.swap(html);
    s->token.swap(token);
}

void ZionJSWkeHost::commitReload() {
    s->pending.clear();
    s->ready=s->trusted=s->requested=false;
    SetTimer(s->window,timer,16,nullptr);
    s->api.wkeLoadHTML(s->view,s->reloadHtml.c_str());
    s->reloadHtml.clear();
}

bool ZionJSWkeHost::create(const ZionJSHostConfig& config, std::string html, Dispatch dispatch)
{
    if (!prepareHtml(html,s->token)) return false;
    s->api.load(config.dll);
    s->debugTarget = debugTarget;
    s->dispatch = std::move(dispatch);
    s->config = config;
    auto instance = GetModuleHandleW(nullptr);
    // Only the first window installs WKE's process-wide hooks.
    State::windows.push_back(s.get());
    s->registered = true;
    if (State::windows.size()==1) {
        ZIONJS_INFO("Initializing WKE");
        s->api.wkeInitialize();
        s->api.wkeJSBindFunction("__zionjsDispatch", State::call, 3);
        WNDCLASSW wc{};
        wc.style = CS_DBLCLKS;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpfnWndProc = State::proc;
        wc.lpszClassName = hostClass;
        if (!RegisterClassW(&wc)) return false;
    }
    s->view = s->api.wkeCreateWebView();
    if (!s->view) return false;
    auto dpi = GetDpiForSystem();
    int w = MulDiv(config.width, dpi, 96), h = MulDiv(config.height, dpi, 96);
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    DWORD style=WS_POPUP | WS_SYSMENU;
    if (config.resizable) style |= WS_THICKFRAME;
    if (config.minimize) style |= WS_MINIMIZEBOX;
    if (config.maximize) style |= WS_MAXIMIZEBOX;
    if (!CreateWindowExW(0, hostClass, config.title.c_str(), style,
        x, y, w, h, nullptr, nullptr, instance, s.get())) return false;
    if (!config.icon.empty()) {
        if (config.icon.substr(config.icon.size()-4)==L".ico") {
            s->icon=static_cast<HICON>(LoadImageW(nullptr,config.icon.c_str(),IMAGE_ICON,0,0,LR_LOADFROMFILE));
        } else {
            ULONG_PTR token{};
            Gdiplus::GdiplusStartupInput input;
            if (Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok) {
                { Gdiplus::Bitmap bitmap(config.icon.c_str());
                  if (bitmap.GetLastStatus()==Gdiplus::Ok) bitmap.GetHICON(&s->icon); }
                Gdiplus::GdiplusShutdown(token);
            }
        }
        if (!s->icon) throw ZionJSError("Cannot load window icon");
        s->setIcon(s->icon);
    }
    s->resize();
    s->api.wkeSetZoomFactor(s->view, GetDpiForWindow(s->window) / 96.f);
    s->api.wkeOnURLChanged(s->view, State::urlChanged, s.get());
    s->api.wkeOnRepaintRequested(s->view, State::repaintRequested, s.get());
    if (!SetTimer(s->window, timer, 16, nullptr)) return false;
    ZIONJS_DEBUG("Load WKE document hwnd=%p bytes=%zu",s->window,html.size());
    auto load=ZionJSLoadScope::current;
    if (load && debugTarget && !load->prepare(load->context,s->view,s->window,debugTarget->luaState(),html.c_str()))
        return false;
    s->api.wkeLoadHTML(s->view, html.c_str());

    return true;
}

HWND ZionJSWkeHost::hwnd() const { return s->window; }
bool ZionJSWkeHost::ready() const { return s->ready; }
bool ZionJSWkeHost::closed() const { return s->closed; }
bool ZionJSWkeHost::failed() const { return s->blocked; }
std::string ZionJSWkeHost::evaluate(const std::string& code) {
    if (!s->trusted || s->closed || !s->ready || s->inCall) return {};
    auto& api=s->api;
    if (!s->runScript)
        s->runScript=reinterpret_cast<decltype(&wkeRunJS)>(GetProcAddress(api.dll,"wkeRunJS"));
    if (!s->runScript) throw ZionJSError("Missing wkeRunJS");
    auto value=s->runScript(s->view,code.c_str());
    auto text=api.wkeJSToTempString(api.wkeGlobalExec(s->view),value);
    return text ? text : "";
}
void* ZionJSWkeHost::webView() const { return s->view; }
void ZionJSWkeHost::show()
{
    s->requested=true;
    s->initialShow=SW_SHOW;
    if (s->ready && !s->closed)
        ShowWindow(s->window,IsIconic(s->window) ? SW_RESTORE : SW_SHOW);
}
void ZionJSWkeHost::push(const char* name, const std::string& json)
{
    if (s->closed || s->blocked) return;
    s->pending.emplace_back(name, json);
    s->wake();
}
