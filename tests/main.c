/* C consumer exercising all three public import libraries. */
#include "zionjs.h"
#include "lua.h"
#include "lauxlib.h"
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "wke.h"

typedef struct Host {
    lua_State* lua;
    int smoke, verified, classic;
    char reply[256];
} Host;

static const char* __cdecl handle(ZionWindow* window, const char* method, const char* args, void* context) {
    Host* host=(Host*)context;
    if (!strcmp(method,"host.info")) {
        /* Use our own state in the same lua51.dll used by ZUT. No evaluation of JS input. */
        if (luaL_dostring(host->lua,"return 6 * 7")) return NULL;
        int answer=(int)lua_tointeger(host->lua,-1);
        lua_pop(host->lua,1);
        sprintf_s(host->reply,sizeof(host->reply),
            "{\"answer\":%d,\"pid\":%lu,\"cache\":\"%s\",\"theme\":\"%s\"}",answer,GetCurrentProcessId(),zionGetCacheState(window),host->classic?"classic":"");
        return host->reply;
    }
    if (!strcmp(method,"demo.checked") && host->smoke) {
        if (!strcmp(args,"{\"ok\":true}")) ++host->verified;
        zionClose(window);
        return "{}";
    }
    return NULL;
}

/* The host owns its exit policy. This example quits when both HWNDs are gone. */
static HWND first,second;
static void CALLBACK checkClosed(HWND hwnd,UINT msg,UINT_PTR id,DWORD now) {
    if (!IsWindow(first) && !IsWindow(second)) zionQuitLoop();
}
static int runPair(ZionWindow* a,ZionWindowOptions opts,Host* host) {
    opts.entry="tests/layout.xml";
    ZionWindow* b=zionCreateWindow(&opts);
    if (!b) { zionDestroyWindow(a); return 1; }
    first=(HWND)zionGetHwnd(a);
    second=(HWND)zionGetHwnd(b);
    RECT r;
    GetWindowRect(first,&r);
    SetWindowPos(second,NULL,r.left+52,r.top+44,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);
    UINT_PTR timer=SetTimer(NULL,0,75,checkClosed);
    int code=1;
    if (timer && zionGetLuaState(a)!=zionGetLuaState(b) && zionGetWebView(a)!=zionGetWebView(b)) {
        zionShowWindow(a);
        zionShowWindow(b);
        if (host->smoke) {
            zionPost(a,"verify","{}");
            zionPost(b,"verify","{}");
        }
        code=zionRunLoop();
        if (!code && host->smoke && host->verified!=2) code=4;
    }
    if (timer) KillTimer(NULL,timer);
    if (IsWindow(first)) zionDestroyWindow(a);
    if (IsWindow(second)) zionDestroyWindow(b);
    return code;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR tail,int show) {
    int argc, multi=0;
    wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    Host host={0};
    ZionWindowOptions opts={0};
    char file[512]="hello.xml";
    opts.size=sizeof(opts);
    char entry[sizeof(file)+8];
    opts.entry=entry;
    opts.onMessage=handle;
    opts.user=&host;
    for (int i=1;i<argc;++i) {
        if (!wcscmp(argv[i],L"--classic")) host.classic=1;
        else if (!wcscmp(argv[i],L"--multi")) multi=1;
        else if (!wcscmp(argv[i],L"--smoke")) host.smoke=1;
        else if (!WideCharToMultiByte(CP_UTF8,0,argv[i],-1,file,sizeof(file),NULL,NULL)) return 2;
    }
    LocalFree(argv);
    sprintf_s(entry,sizeof(entry),"tests/%s",file);
    SetProcessDPIAware();
    if ((zionGetVersion() >> 16) != 2 || !wkeVersion()) return 5;
    host.lua=luaL_newstate();
    if (!host.lua) return 3;
    ZionWindow* window=zionCreateWindow(&opts);
    int code=1;
    if (window && multi) code=runPair(window,opts,&host);
    else if (window) {
        if (host.smoke) zionPost(window,"verify","{}");
        code=zionRunWindow(window);
        if (!code && host.smoke && !host.verified) code=4;
    }
    if (code) {
        const char* why=zionGetLastError();
        if (host.smoke) {
            fprintf(stderr,"ZionJS: %s\n",why);
        } else {
            wchar_t msg[2048];
            MultiByteToWideChar(CP_UTF8,0,why,-1,msg,2048);
            MessageBoxW(NULL,msg,L"ZionJS",MB_ICONERROR);
        }
    }
    lua_close(host.lua);
    return code?1:0;
}
