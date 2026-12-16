#include "wke_host.h"
#include "wke.h"
#include <stdexcept>
#include <windowsx.h>
#include <objbase.h>
#include <algorithm>
#include <vector>

namespace {
#define WKE_SYMBOLS(X) \
    X(wkeInit) X(wkeShutdown) X(wkeCreateWebView) X(wkeDestroyWebView) \
    X(wkeSetClientHandler) X(wkeToStringW) X(wkeLoadHTML) X(wkeStopLoading) \
    X(wkeIsLoadFailed) X(wkeIsDocumentReady) X(wkeGlobalExec) \
    X(wkeResize) X(wkeIsDirty) X(wkePaint2) X(wkeSetZoomFactor) \
    X(wkeFocus) X(wkeUnfocus) X(wkePaste) X(wkeMouseEvent) X(wkeContextMenuEvent) X(wkeMouseWheel) \
    X(wkeKeyDown) X(wkeKeyUp) X(wkeKeyPress) \
    X(jsGetWebView) X(jsGlobalObject) X(jsBindFunction) X(jsArgCount) \
    X(jsArgType) X(jsArg) X(jsToString) X(jsString) X(jsGetGlobal) \
    X(jsIsFunction) X(jsCallGlobal) X(jsIsTrue)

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
        if (!dll) throw std::runtime_error("Cannot load wke.dll or its dependencies. Win32 error " + std::to_string(GetLastError()));
#define LOAD_API(f) f = reinterpret_cast<decltype(f)>(GetProcAddress(dll, #f)); \
        if (!f) { throw std::runtime_error("Missing WKE export: " #f); }
        WKE_SYMBOLS(LOAD_API)
#undef LOAD_API
        // WKE threads can still return into the DLL after wkeShutdown.
        // Keep its code mapped until process exit, even after the host releases it.
        HMODULE pinned = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                reinterpret_cast<LPCWSTR>(dll), &pinned))
            throw std::runtime_error("Cannot pin wke.dll");
    }
    ~Api() { if (dll) FreeLibrary(dll); }
};
#undef WKE_SYMBOLS
constexpr wchar_t hostClass[] = L"ZionJS.WkeHost";
constexpr UINT timer = 1;
}

struct WkeHost::State
{
    static State* active;
    Api api;
    HWND window = nullptr;
    wkeWebView view = nullptr;
    wkeClientHandler handler = { nullptr, urlChanged };
    Dispatch dispatch;
    HostConfig config;
    std::string token;
    bool closed = false, classRegistered = false;
    bool initialized = false, trusted = false, blocked = false, ready = false;
    bool inCall = false, pumping = false;
    bool trackingMouse = false, releasingLeft = false, pasteRequested = false;
    int width = 0, height = 0;
    std::vector<DWORD> pixels;
    std::vector<std::pair<std::string, std::string>> pending;

    ~State()
    {
        trusted = false;
        if (window) KillTimer(window, timer);
        if (view)
        {
            api.wkeSetClientHandler(view, nullptr);
            api.wkeDestroyWebView(view);
            view = nullptr;
        }
        if (window) DestroyWindow(window);
        if (classRegistered) UnregisterClassW(hostClass, GetModuleHandleW(nullptr));
        if (initialized) api.wkeShutdown();
        if (active == this) active = nullptr;
    }

    static void urlChanged(const wkeClientHandler* client, wkeString url)
    {
        if (!active) return;
        auto& self = *active;
        if (client != &self.handler) return;
        const wchar_t* value = self.api.wkeToStringW(url);
        if (!self.blocked && !self.trusted && value && !*value)
        {
            self.trusted = true;

            return;
        }
        // This ABI reports commits, not requests. Revoke before the new document runs.
        self.blocked = true;
        self.ready = self.trusted = false;
        self.pending.clear();

        InvalidateRect(self.window, nullptr, TRUE);
    }

    static jsValue JS_CALL call(jsExecState es)
    {
        auto& self = *active;
        auto& a = self.api;
        if (!self.trusted || self.inCall || a.jsGetWebView(es) != self.view
            || a.jsGlobalObject(es) != a.jsGlobalObject(a.wkeGlobalExec(self.view))
            || a.jsArgCount(es) != 3 || a.jsArgType(es, 0) != JSTYPE_STRING
            || a.jsArgType(es, 1) != JSTYPE_STRING || a.jsArgType(es, 2) != JSTYPE_STRING
            || self.token != a.jsToString(es, a.jsArg(es, 0)))
            return a.jsString(es, "{\"ok\":false}");
        try {
            std::string method = a.jsToString(es, a.jsArg(es, 1));
            std::string args = a.jsToString(es, a.jsArg(es, 2));
            if (method == "editorPaste") {
                self.pasteRequested = self.releasingLeft;
                return a.jsString(es, self.pasteRequested ? "{\"ok\":true}" : "{\"ok\":false}");
            }
            if (method == "getWindowState")
                return a.jsString(es, IsZoomed(self.window) ? "{\"maximized\":true}" : "{\"maximized\":false}");
            if (method == "window.classic" || method == "window.default") {
                self.config.classic = method == "window.classic";
                return a.jsString(es, "{\"ok\":true}");
            }
            if (method == "window.close" || method == "window.minimize" || method == "window.toggleMaximize") {
                auto cmd = method == "window.close" ? SC_CLOSE : method == "window.minimize" ?
                    SC_MINIMIZE : IsZoomed(self.window) ? SC_RESTORE : SC_MAXIMIZE;
                PostMessageW(self.window, WM_SYSCOMMAND, cmd, 0);
                return a.jsString(es, "{\"ok\":true}");
            }
            self.inCall = true;
            auto result = self.dispatch(method, args);
            self.inCall = false;
            return a.jsString(es, result.c_str());
        } catch (...) {
            self.inCall = false;
            return a.jsString(es, "{\"ok\":false,\"error\":\"native callback failed\"}");
        }
    }

    void tick()
    {
        // ZionRun dispatches the thread's WebKit TimerWindow messages.
        // wkeUpdate would additionally look up an unscoped TimerWindow by class.
        if (blocked || api.wkeIsLoadFailed(view))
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
            ready = api.jsIsTrue(api.jsGetGlobal(es, "__zionReady"));
            if (ready) ShowWindow(window, SW_SHOW);
        }
        if (ready && !pending.empty())
        {
            decltype(pending) batch;
            batch.swap(pending);
            for (const auto& item : batch)
            {
                if (!trusted) break;
                auto es = api.wkeGlobalExec(view);
                auto fn = api.jsGetGlobal(es, "__zionEvent");
                if (!api.jsIsFunction(fn)) continue;
                jsValue args[] = {api.jsString(es,item.first.c_str()), api.jsString(es,item.second.c_str())};
                api.jsCallGlobal(es, fn, args, 2);
            }
        }
        if (IsWindowVisible(window) && !IsIconic(window) && api.wkeIsDirty(view))
            InvalidateRect(window, nullptr, FALSE);
    }

    void resize()
    {
        RECT r{};
        GetClientRect(window, &r);
        if (r.right <= 0 || r.bottom <= 0 || (width == r.right && height == r.bottom)) return;
        width = r.right;
        height = r.bottom;
        pixels.resize(size_t(width) * height);
        api.wkeResize(view, width, height);
        InvalidateRect(window, nullptr, FALSE);
    }

    void paint()
    {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        if (trusted && !pixels.empty())
        {
            api.wkePaint2(view, pixels.data(), width * 4);
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            info.bmiHeader.biWidth = width;
            info.bmiHeader.biHeight = -height;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            SetDIBitsToDevice(dc, 0, 0, width, height, 0, 0, 0, height,
                pixels.data(), &info, DIB_RGB_COLORS);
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
        if (!IsZoomed(hwnd))
        {
            const int edge = px(4);
            const bool left = pt.x < edge, right = pt.x >= r.right - edge;
            if (pt.y < edge) return left ? HTTOPLEFT : right ? HTTOPRIGHT : HTTOP;
            if (pt.y >= r.bottom - edge) return left ? HTBOTTOMLEFT : right ? HTBOTTOMRIGHT : HTBOTTOM;
            if (left || right) return left ? HTLEFT : HTRIGHT;
        }
        const bool classic = config.classic;
        if (pt.y < px(classic ? 25 : 39) && pt.x < r.right - px(classic ? 61 : 139))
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
        if (self && self->inCall && msg == WM_CLOSE) return 0;
        if (!self || !self->view || self->inCall)
            return DefWindowProcW(h, msg, wp, lp);
        auto& a = self->api;
        auto v = self->view;
        switch (msg)
        {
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
        }
            return 0;
        case WM_CLOSE:
            self->closed = true;
            ShowWindow(h, SW_HIDE);
            return 0;
        case WM_TIMER:
            if (wp == timer && !self->pumping)
            {
                self->pumping = true;
                self->tick();
                self->pumping = false;
            }
            return 0;
        case WM_ERASEBKGND: return 1;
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
        case WM_SETFOCUS: a.wkeFocus(v); return 0;
        case WM_KILLFOCUS: a.wkeUnfocus(v); return 0;
        case WM_MOUSEMOVE:
            if (!self->trackingMouse)
            {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
                self->trackingMouse = TrackMouseEvent(&track) != FALSE;
            }
            break;
        case WM_MOUSELEAVE:
            self->trackingMouse = false;
            a.wkeMouseEvent(v, WM_MOUSELEAVE, 0, 0, 0);
            return 0;
        case WM_MOUSEWHEEL:
        {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &pt);
            a.wkeMouseWheel(v, pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wp), LOWORD(wp));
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
            if (wp != VK_F4 && a.wkeKeyDown(v, UINT(wp), HIWORD(lp), msg == WM_SYSKEYDOWN)) return 0;
            break;
        case WM_KEYUP: case WM_SYSKEYUP:
            if (a.wkeKeyUp(v, UINT(wp), HIWORD(lp), msg == WM_SYSKEYUP)) return 0;
            break;
        case WM_CHAR: case WM_SYSCHAR:
            if (a.wkeKeyPress(v, UINT(wp), HIWORD(lp), msg == WM_SYSCHAR)) return 0;
            break;
        }
        if (msg >= WM_MOUSEMOVE && msg <= WM_MBUTTONDBLCLK)
        {
            self->releasingLeft = msg == WM_LBUTTONUP;
            a.wkeMouseEvent(v, msg, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), UINT(wp));
            self->releasingLeft = false;
            if (self->pasteRequested)
            {
                self->pasteRequested = false;
                if (self->trusted && GetFocus() == h) a.wkePaste(v);
            }
            // WKE exposes contextmenu separately from mouse press/release.
            if (msg == WM_RBUTTONUP)
                a.wkeContextMenuEvent(v, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), UINT(wp));
            return 0;
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

WkeHost::State* WkeHost::State::active = nullptr;
WkeHost::WkeHost() : s(new State) {}
WkeHost::~WkeHost() = default;

bool WkeHost::create(const HostConfig& config, std::string html, Dispatch dispatch)
{
    // jsBindFunction is process-wide. Only this main document receives the
    // per-load capability. A new frame/global cannot invoke the dispatcher.
    GUID id{};
    wchar_t guid[40];
    auto head = html.find("<head>");
    if (State::active || head == std::string::npos || FAILED(CoCreateGuid(&id))
        || !StringFromGUID2(id, guid, _countof(guid))) return false;
    s->api.load(config.dll);
    for (auto c = guid; *c; ++c) s->token.push_back(static_cast<char>(*c));
    html.insert(head + 6,
        "<script>(function(send,key){"
        "window.wkeCallNative=function(name,json){return send(key,name,json);};"
        "document.addEventListener('click',function(e){"
        "for(var n=e.target;n;n=n.parentNode)if(n.tagName==='A'){e.preventDefault();break;}},true);"
        "document.addEventListener('submit',function(e){e.preventDefault();},true);"
        "window.open=function(){return null;};"
        "var tag=document.getElementsByTagName('script')[0];tag.parentNode.removeChild(tag);"
        "})(window.__zionDispatch,'" + s->token + "');</script>");
    if (config.classic) html.insert(head+6, "<script>window.__zionClassic=true;</script>");
    s->dispatch = std::move(dispatch);
    s->config = config;
    State::active = s.get();
    s->api.wkeInit();
    s->initialized = true;
    s->api.jsBindFunction("__zionDispatch", State::call, 3);
    s->view = s->api.wkeCreateWebView();
    if (!s->view) return false;
    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = State::proc;
    wc.lpszClassName = hostClass;
    if (!RegisterClassW(&wc)) return false;
    s->classRegistered = true;
    auto dpi = GetDpiForSystem();
    int w = MulDiv(config.width, dpi, 96), h = MulDiv(config.height, dpi, 96);
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    if (!CreateWindowExW(0, hostClass, config.title.c_str(), WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
        x, y, w, h, nullptr, nullptr, wc.hInstance, s.get())) return false;
    s->resize();
    s->api.wkeSetZoomFactor(s->view, GetDpiForWindow(s->window) / 96.f);
    s->api.wkeSetClientHandler(s->view, &s->handler);
    if (!SetTimer(s->window, timer, 16, nullptr)) return false;
    s->api.wkeLoadHTML(s->view, html.c_str());

    return true;
}

HWND WkeHost::hwnd() const { return s->window; }
bool WkeHost::ready() const { return s->ready; }
bool WkeHost::closed() const { return s->closed; }
bool WkeHost::failed() const { return s->blocked; }
void WkeHost::push(const char* name, const std::string& json)
{
    if (!s->blocked) s->pending.emplace_back(name, json);
}
