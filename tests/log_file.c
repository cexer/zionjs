#include "log_file.h"
#include "zionjs.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>

static SRWLOCK lock = SRWLOCK_INIT;
static wchar_t path[32768];
static size_t folderLength;
static HANDLE file = INVALID_HANDLE_VALUE;
static unsigned fileDay;

static int openDay(const SYSTEMTIME* t) {
    unsigned day = t->wYear*10000u + t->wMonth*100u + t->wDay;
    if (file != INVALID_HANDLE_VALUE && day == fileDay) return 1;
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    file = INVALID_HANDLE_VALUE;
    path[folderLength] = 0;
    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    swprintf_s(path+folderLength, _countof(path)-folderLength, L"\\tests-%04u-%02u-%02u.log",
               (unsigned)t->wYear, (unsigned)t->wMonth, (unsigned)t->wDay);
    // Append at the OS level, even when two test processes share the same file.
    file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    fileDay = day;
    return file != INVALID_HANDLE_VALUE;
}

static void __cdecl onLog(int level, const char* source, int line, const char* message, void* opaque) {
    static const char* labels[] = {"DEBUG","INFO","WARNING","ERROR"};
    SYSTEMTIME t;
    AcquireSRWLockExclusive(&lock);
    GetLocalTime(&t);
    char prefix[256];
    int n = snprintf(prefix, sizeof(prefix), "%04u-%02u-%02u %02u:%02u:%02u.%03u [%s] [%lu:%lu] ",
                     (unsigned)t.wYear,(unsigned)t.wMonth,(unsigned)t.wDay,
                     (unsigned)t.wHour,(unsigned)t.wMinute,(unsigned)t.wSecond,(unsigned)t.wMilliseconds,
                     labels[level],GetCurrentProcessId(),GetCurrentThreadId());
    int tail = _scprintf("%s:%d %s\r\n", source, line, message);
    if (n > 0 && (size_t)n < sizeof(prefix) && tail > 0) {
        size_t size = (size_t)n + tail;
        char local[1024];
        char* record = size < sizeof(local) ? local : malloc(size+1);
        if (record) {
            memcpy(record,prefix,n);
            sprintf_s(record+n,tail+1,"%s:%d %s\r\n",source,line,message);
            DWORD written = 0;
            if (!openDay(&t) || !WriteFile(file,record,(DWORD)size,&written,NULL) || written!=size)
                OutputDebugStringW(L"ZionJS tests: cannot append daily log\n");
            if (opaque) fwrite(record,1,size,(FILE*)opaque);
            if (record!=local) free(record);
        }
    }
    ReleaseSRWLockExclusive(&lock);
}

void __cdecl onConsole(ZionJSWindow* window, int level, const char* source, int line,
                        const char* message, void* opaque) {
    (void)opaque;
    char label[96];
    sprintf_s(label,sizeof(label),"[Web %p] %.48s",zionjsGetHwnd(window),source);
    onLog(level,label,line,message,NULL);
}

static void stopLogging(void) {
    zionjsSetLogOptions(NULL);
    AcquireSRWLockExclusive(&lock);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    file = INVALID_HANDLE_VALUE;
    ReleaseSRWLockExclusive(&lock);
}

int startLogging(int smoke) {
    DWORD len = GetModuleFileNameW(NULL,path,_countof(path));
    if (!len || len >= _countof(path)-32) return 0;
    wchar_t* last = wcsrchr(path,L'\\');
    if (!last) return 0;
    wcscpy_s(last, _countof(path)-(last-path), L"\\log");
    folderLength = wcslen(path);
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (!openDay(&t)) return 0;
    ZionJSLogOptions options = {ZIONJS_LOG_DEBUG,onLog,smoke ? stderr : NULL};
    if (atexit(stopLogging) || !zionjsSetLogOptions(&options)) {
        stopLogging();
        return 0;
    }
    onLog(ZIONJS_LOG_INFO,"tests.exe",0,"Session started",options.opaque);
    return 1;
}
