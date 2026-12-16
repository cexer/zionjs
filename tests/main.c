/* C consumer exercising all three public import libraries. */
#include "zionjs.h"
#include "log_file.h"
#include "lua.h"
#include "lauxlib.h"
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "wke.h"

enum { REPLY_BYTES = 256 };

typedef struct Host {
    lua_State* lua;
    int smoke, verified, alternate;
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
            "{\"answer\":%d,\"pid\":%lu,\"cache\":\"%s\",\"theme\":\"%s\"}",answer,GetCurrentProcessId(),zionjsGetCacheState(window),host->alternate?"default":"");
        return host->reply;
    }
    if (!strcmp(method,"demo.checked") && host->smoke) {
        if (!strcmp(args,"{\"ok\":true}")) ++host->verified;
        zionjsCloseWindow(window);
        return "{}";
    }
    return NULL;
}

/* The host owns its exit policy. This example quits when both HWNDs are gone. */
static HWND first,second;
static void CALLBACK checkClosed(HWND hwnd,UINT msg,UINT_PTR id,DWORD now) {
    if (!IsWindow(first) && !IsWindow(second)) zionjsQuitLoop();
}
static int runPair(ZionJSWindow* a,ZionJSWindowOptions opts,Host* host) {
    opts.entry="tests/layout.xml";
    ZionJSWindow* b=zionjsCreateWindow(&opts);
    if (!b) { zionjsDestroyWindow(a); return 1; }
    first=(HWND)zionjsGetHwnd(a);
    second=(HWND)zionjsGetHwnd(b);
    RECT r;
    GetWindowRect(first,&r);
    SetWindowPos(second,NULL,r.left+52,r.top+44,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
    UINT_PTR timer=SetTimer(NULL,0,75,checkClosed);
    int code=1;
    if (timer && zionjsGetLuaState(a)!=zionjsGetLuaState(b) && zionjsGetWebView(a)!=zionjsGetWebView(b)) {
        zionjsShowWindow(a);
        zionjsShowWindow(b);
        if (host->smoke) {
            zionjsPostToWeb(a,"verify","{}");
            zionjsPostToWeb(b,"verify","{}");
        }
        code=zionjsRunLoop();
        if (!code && host->smoke && host->verified!=2) code=4;
    }
    if (timer) KillTimer(NULL,timer);
    if (IsWindow(first)) zionjsDestroyWindow(a);
    if (IsWindow(second)) zionjsDestroyWindow(b);
    return code;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR tail,int show) {
    int argc, multi=0, previewTip=0;
    const char* requested=NULL;
    wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    Host host={0};
    ZionJSWindowOptions opts={0};
    char file[512]="hello.xml";
    opts.size=sizeof(opts);
    char entry[sizeof(file)+8];
    opts.entry=entry;
    opts.onWebCall=handle;
    opts.onConsole=onConsole;
    opts.opaque=&host;
    for (int i=1;i<argc;++i) {
        if (!wcscmp(argv[i],L"--lang=en_US")) requested="en_US";
        else if (!wcscmp(argv[i],L"--lang=zh_CN")) requested="zh_CN";
        else if (!wcscmp(argv[i],L"--preview-tip")) previewTip=1;
        else if (!wcscmp(argv[i],L"--alternate")) host.alternate=1;
        else if (!wcscmp(argv[i],L"--multi")) multi=1;
        else if (!wcscmp(argv[i],L"--smoke")) host.smoke=1;
        else if (!WideCharToMultiByte(CP_UTF8,0,argv[i],-1,file,sizeof(file),NULL,NULL)) return 2;
    }
    LocalFree(argv);
    sprintf_s(entry,sizeof(entry),"tests/%s",file);
    SetProcessDPIAware();
    if (zionjsGetVersion() != ZIONJS_ABI_VERSION || !wkeVersion()) return 5;
    if (!startLogging(host.smoke)) {
        if (host.smoke) fprintf(stderr,"Cannot open tests log beside tests.exe\n");
        else MessageBoxW(NULL,L"Cannot open the log file in the log folder beside tests.exe.",L"ZionJS",MB_ICONERROR);
        return 8;
    }
    const char* os = zionjsGetOSLanguage();
    const char* language = !strncmp(os,"zh_",3) || !strcmp(os,"zh") ? "zh_CN" : "en_US";
    if (requested) language=requested;
    if (!zionjsLoadTranslateTable("tests/zh_CN.xml") ||
        !zionjsLoadTranslateTable("tests/en_US.xml") ||
        !zionjsSetTranslateLanuage(language) ||
        !zionjsGetTranslateTable("en_US") ||
        strcmp(zionjsGetTranslateString("hello.greet","",NULL), !strcmp(language,"en_US") ? "Greet" : "发送问候")) return 7;
    host.lua=luaL_newstate();
    if (!host.lua) return 3;
    /* The callback lends this buffer to ZionJS. The host still owns it. */
    host.reply=zionjsAlloc(REPLY_BYTES);
    if (!host.reply) { lua_close(host.lua); return 6; }
    ZionJSWindow* window=zionjsCreateWindow(&opts);
    int code=1;
    if (window && multi) code=runPair(window,opts,&host);
    else if (window) {
        if (previewTip) zionjsPostToWeb(window,"demo.hover","{}");
        if (host.smoke) zionjsPostToWeb(window,"verify","{}");
        code=zionjsRunWindow(window);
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
