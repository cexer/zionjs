/* C consumer exercising all three public import libraries. */
#include <windows.h>
#include "zionjs.h"
#include "log_file.h"
#include "lua.h"
#include "lauxlib.h"
#include <shellapi.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "wke.h"

enum { REPLY_BYTES = 256 };

typedef struct Host {
    lua_State* lua;
    int smoke, verified, alternate, live, running, dropping;
    unsigned released;
    char* reply;
} Host;

static const char* __cdecl handle(ZionJSWindow* window, const char* method, const char* args, void* opaque) {
    Host* host=(Host*)opaque;
    if (!strcmp(method,"demo.language")) {
        const char* language=!strcmp(args,"\"en_US\"")?"en_US":"zh_CN";
        return zionjsSetTranslateLanuage(language)?"true":"false";
    }
    if (!strcmp(method,"host.info")) {
        /* Use our own state in the same lua51.dll used by ZUT. No evaluation of JS input. */
        if (luaL_dostring(host->lua,"return 6 * 7")) return NULL;
        int answer=(int)lua_tointeger(host->lua,-1);
        lua_pop(host->lua,1);
        sprintf_s(host->reply,REPLY_BYTES,
            "{\"answer\":%d,\"pid\":%lu,\"cache\":\"%s\",\"theme\":\"%s\"}",answer,GetCurrentProcessId(),zionjsGetCacheState(window),host->alternate?"modern":"");
        return host->reply;
    }
    if (!strcmp(method,"demo.checked") && host->smoke) {
        if (!strcmp(args,"{\"ok\":true}")) ++host->verified;
        zionjsCloseWindow(window);
        return "{}";
    }
    return NULL;
}

/* Interactive previews share the UI thread and the translation tables.
   Bind the drop target to the document HWND, including every preview. */
static int showInteractive(ZionJSWindow* window, Host* host);

static void openDrop(HDROP drop, Host* host) {
    UINT count=DragQueryFileW(drop,0xffffffff,NULL,0);
    for (UINT i=0; i<count; ++i) {
        UINT length=DragQueryFileW(drop,i,NULL,0);
        if (length<5 || length>=32768) continue;
        wchar_t* path=zionjsAlloc((length+1)*sizeof(*path));
        if (!path) break;
        if (DragQueryFileW(drop,i,path,length+1)==length && !_wcsicmp(path+length-4,L".xml")) {
            int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,-1,NULL,0,NULL,NULL);
            char* file=size ? zionjsAlloc(size) : NULL;
            if (file && WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,-1,file,size,NULL,NULL)) {
                ZionJSWindowOptions options={0};
                options.size=sizeof(options);
                options.entry=file;
                options.preview=1;
                options.opaque=host;
                options.onWebCall=handle;
                options.onConsole=onConsole;
                /* Creation checks the parsed document root before running any template. */
                ZionJSWindow* preview=zionjsCreateWindow(&options);
                if (preview) showInteractive(preview,host);
            }
            zionjsFree(file);
        }
        zionjsFree(path);
    }
}

static LRESULT CALLBACK dropProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                 UINT_PTR id, DWORD_PTR data) {
    Host* host=(Host*)data;
    if (msg==WM_DROPFILES) {
        if (!host->smoke && !host->dropping) {
            host->dropping=1;
            openDrop((HDROP)wp,host);
            host->dropping=0;
        }
        DragFinish((HDROP)wp);
        return 0;
    }
    if (msg==WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd,dropProc,id);
        ++host->released;
        if (--host->live==0 && host->running) zionjsQuitLoop();
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

static int showInteractive(ZionJSWindow* window, Host* host) {
    HWND hwnd=(HWND)zionjsGetHwnd(window);
    if (!hwnd || !SetWindowSubclass(hwnd,dropProc,1,(DWORD_PTR)host)) {
        zionjsDestroyWindow(window);
        return 0;
    }
    ++host->live;
    if (!host->smoke) DragAcceptFiles(hwnd,TRUE);
    if (zionjsShowWindow(window)) return 1;
    zionjsDestroyWindow(window);
    return 0;
}

static int interactiveLoop(Host* host) {
    int result=0;
    host->running=1;
    while (host->live) {
        unsigned released=host->released;
        result=zionjsRunLoop();
        /* A failed page is released by the framework. Keep other windows live. */
        if (!result || !host->live || released==host->released) break;
    }
    host->running=0;
    return result;
}

static int runPair(ZionJSWindow* a,ZionJSWindowOptions opts,Host* host) {
    opts.entry="tests/layout.xml";
    ZionJSWindow* b=zionjsCreateWindow(&opts);
    if (!b) { zionjsDestroyWindow(a); return 1; }
    if (zionjsGetLuaState(a)==zionjsGetLuaState(b) || zionjsGetWebView(a)==zionjsGetWebView(b)) {
        zionjsDestroyWindow(b);
        zionjsDestroyWindow(a);
        return 1;
    }
    RECT r;
    GetWindowRect((HWND)zionjsGetHwnd(a),&r);
    SetWindowPos((HWND)zionjsGetHwnd(b),NULL,r.left+52,r.top+44,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
    if (host->smoke) {
        zionjsPostToWeb(a,"verify","{}");
        zionjsPostToWeb(b,"verify","{}");
    }
    int shownA=showInteractive(a,host);
    int shownB=showInteractive(b,host);
    int result=(shownA || shownB) ? interactiveLoop(host) : 1;
    if (!result && host->smoke && host->verified!=2) result=4;
    return result;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR tail,int show) {
    int argc, multi=0, previewTip=0;
    char requested[LOCALE_NAME_MAX_LENGTH]={0};
    wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    Host host={0};
    ZionJSWindowOptions opts={0};
    char file[512]="gallary.xml";
    opts.size=sizeof(opts);
    char entry[sizeof(file)+8];
    opts.entry=entry;
    opts.onWebCall=handle;
    opts.onConsole=onConsole;
    opts.opaque=&host;
    for (int i=1;i<argc;++i) {
        if (!wcsncmp(argv[i],L"--lang=",7)) {
            if (!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,argv[i]+7,-1,requested,sizeof(requested),NULL,NULL)) return 2;
        }
        else if (!wcscmp(argv[i],L"--preview-tip")) previewTip=1;
        else if (!wcscmp(argv[i],L"--alternate")) host.alternate=1;
        else if (!wcscmp(argv[i],L"--multi")) multi=1;
        else if (!wcscmp(argv[i],L"--smoke")) host.smoke=1;
        else if (!WideCharToMultiByte(CP_UTF8,0,argv[i],-1,file,sizeof(file),NULL,NULL)) return 2;
    }
    LocalFree(argv);
    sprintf_s(entry,sizeof(entry),"tests/%s",file);
    SetProcessDPIAware();
    if (zionjsGetVersion() != ZIONJS_ABI_VERSION || !wkeGetVersion()) return 5;
    if (!startLogging(host.smoke)) {
        if (host.smoke) fprintf(stderr,"Cannot open tests log beside tests.exe\n");
        else MessageBoxW(NULL,L"Cannot open the log file in the log folder beside tests.exe.",L"ZionJS",MB_ICONERROR);
        return 8;
    }
    const char* os = zionjsGetOSLanguage();
    const char* language = !strncmp(os,"zh_",3) || !strcmp(os,"zh") ? "zh_CN" : "en_US";
    if (*requested) language=requested;
    int english=zionjsLoadTranslateTable("tests/en_US.xml");
    int chinese=zionjsLoadTranslateTable("tests/zh_CN.xml");
    if ((!english && !chinese) || !zionjsSetTranslateLanuage(language)) return 7;
    if (host.smoke && strcmp(zionjsGetTranslateString("hello.greet","",NULL),
            chinese && (!_stricmp(language,"zh_CN") || !_stricmp(language,"zh-CN")) ? "发送问候" : "Greet")) return 7;
    host.lua=luaL_newstate();
    if (!host.lua) return 3;
    /* The callback lends this buffer to ZionJS. The host still owns it. */
    host.reply=zionjsAlloc(REPLY_BYTES);
    if (!host.reply) { lua_close(host.lua); return 6; }
    /* Interactive samples can be inspected in place. Smoke runs test production mode. */
    if (!host.smoke && !multi) zionjsEnableDevTools(1);
    ZionJSWindow* window=zionjsCreateWindow(&opts);
    int code=1;
    if (window && multi) code=runPair(window,opts,&host);
    else if (window) {
        if (previewTip) zionjsPostToWeb(window,"demo.hover","{}");
        if (host.smoke) zionjsPostToWeb(window,"verify","{}");
        code=host.smoke ? zionjsRunWindow(window) : (showInteractive(window,&host) ? interactiveLoop(&host) : 1);
        if (!code && host.smoke && !host.verified) code=4;
    }
    if (code) {
        const char* why=zionjsGetLastError();
        if (host.smoke) {
            fprintf(stderr,"ZionJS: %s\n",why);
        } else {
            wchar_t msg[2048];
            MultiByteToWideChar(CP_UTF8,0,why,-1,msg,2048);
            MessageBoxW(NULL,msg,L"ZionJS",MB_ICONERROR);
        }
    }
    zionjsFree(host.reply);
    lua_close(host.lua);
    return code?1:0;
}
