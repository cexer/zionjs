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
    int smoke, verified;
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
            "{\"answer\":%d,\"pid\":%lu,\"cache\":\"%s\"}",answer,GetCurrentProcessId(),ZionCacheState(window));
        return host->reply;
    }
    if (!strcmp(method,"demo.checked") && host->smoke) {
        host->verified=strcmp(args,"{\"ok\":true}")==0;
        ZionClose(window);
        return "{}";
    }
    return NULL;
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR tail,int show) {
    int argc;
    wchar_t** argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    Host host={0};
    ZionOptions opts={0};
    char file[512]="hello.xml";
    opts.size=sizeof(opts);
    char entry[sizeof(file)+8];
    opts.entry=entry;
    opts.on_message=handle;
    opts.user=&host;
    opts.width=820; opts.height=510;
    opts.min_width=580; opts.min_height=390;
    for (int i=1;i<argc;++i) {
        if (!wcscmp(argv[i],L"--classic")) opts.classic=1;
        else if (!wcscmp(argv[i],L"--smoke")) host.smoke=1;
        else if (!WideCharToMultiByte(CP_UTF8,0,argv[i],-1,file,sizeof(file),NULL,NULL)) return 2;
    }
    LocalFree(argv);
    sprintf_s(entry,sizeof(entry),"tests/%s",file);
    SetProcessDPIAware();
    if ((ZionVersion() >> 16) != 1 || !wkeVersion()) return 5;
    host.lua=luaL_newstate();
    if (!host.lua) return 3;
    ZionWindow* window=ZionCreate(&opts);
    int code=1;
    if (window) {
        if (host.smoke) ZionPost(window,"verify","{}");
        code=ZionRun(window);
        if (!code && host.smoke && !host.verified) code=4;
        ZionDestroy(window);
    }
    if (code) {
        const char* why=ZionLastError();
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
