#include "preview.h"
#include "cJSON.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <deque>
#include <stdexcept>

namespace {
using Json=std::unique_ptr<cJSON,decltype(&cJSON_Delete)>;
struct Tool {
    fs::path bin,entry,mock;
    Preview panel;
    std::unique_ptr<Preview> live,loading;
    std::vector<std::unique_ptr<Preview>> retired;
    std::deque<std::string> messages;
    std::string reply;
    Watch watch;
    bool watching=true,open=false,pick=false,busy=false;
    int inspect=0, instance=0, hover=-1;
    std::string styleMode, lastStyles;
    ULONGLONG nextStyles=0;
    std::string targetLanguage, targetTheme, openFile;
    bool changeLanguage=false, changeTheme=false;
    std::deque<std::string> scripts, output, edits;
    std::string languages() const {
        return std::string(zionjsGetOSLanguage()).find("zh")==0?"zh_CN":"en_US";
    }
    std::string settings() const {
        std::string themes="[";
        for (const auto& item:fs::directory_iterator(bin/L"zionjs/themes")) {
            if (item.path().extension()!=L".css" || !item.is_regular_file()) continue;
            if (themes.size()>1) themes+=",";
            themes+=quote(item.path().stem().u8string());
        }
        return "{\"os\":"+quote(languages())+",\"themes\":"+themes+"]}";
    }
    void result(const std::string& kind,const std::string& text) {
        if (output.size()>=250) output.pop_front();
        output.push_back("{\"kind\":"+quote(kind)+",\"text\":"+quote(text)+"}");
    }
    void openSource();
    void targetCommands();
    ULONGLONG reloadAt=0,started=0;

    void log(const std::string& message) {
        if (messages.size()>=250) messages.pop_front();
        messages.push_back(message.substr(0,4096));
    }
    void post(const char* event,const std::string& json) {
        if (panel.hwnd) zionjsPostToWeb(panel.window,event,json.c_str());
    }
    void status(const std::string& text) {
        log(text);
        post("status",quote(text));
    }
    void request(const fs::path& file) {
        entry=fs::absolute(file).lexically_normal();
        if (!live || live->file!=entry) {
            targetLanguage=languages();
            targetTheme.clear();
        }
        watch.clear();
        watch.add(entry.parent_path());
        watch.add(bin/L"zionjs");
        watch.add(bin/L"zdevtools");
        auto languages=entry.parent_path().parent_path()/L"lang";
        if (fs::is_directory(languages)) watch.add(languages);
        if (!mock.empty()) watch.add(mock.parent_path());
        reloadAt=GetTickCount64();
    }
    void choose() {
        wchar_t path[32768]{};
        OPENFILENAMEW of{sizeof(of)};
        of.hwndOwner=panel.hwnd;
        of.lpstrFilter=L"ZionJS window (*.xml)\0*.xml\0";
        of.lpstrFile=path;
        of.nMaxFile=32768;
        of.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
        if (GetOpenFileNameW(&of)) request(path);
    }
    void dispose(std::unique_ptr<Preview>& item) {
        if (!item) return;
        if (item->hwnd) {
            zionjsDestroyWindow(item->window);
            retired.push_back(std::move(item));
        } else item.reset();
    }
    void position(HWND next) {
        RECT previewRect{};
        GetWindowRect(next,&previewRect);
        MONITORINFO monitor{sizeof(monitor)};
        if (!GetMonitorInfoW(MonitorFromWindow(panel.hwnd,MONITOR_DEFAULTTONEAREST),&monitor)) return;
        auto area=monitor.rcWork;
        int w=previewRect.right-previewRect.left;
        int left=std::max(area.left,area.right-w);
        UINT flags=SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE;
        SetWindowPos(panel.hwnd,nullptr,area.left,area.top,0,0,flags);
        SetWindowPos(next,nullptr,left,area.top,0,0,flags);
    }
    void tick();
    void load();
} tool;

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR context) {
    auto& doc=*reinterpret_cast<Preview*>(context);
    if (msg==WM_NCDESTROY) {
        RemoveWindowSubclass(h,proc,id);
        doc.hwnd=nullptr;
        if (&doc==&tool.panel) zionjsQuitLoop();
    } else if (msg==WM_DROPFILES) {
        auto drop=reinterpret_cast<HDROP>(wp);
        wchar_t file[32768]{};
        if (DragQueryFileW(drop,0,file,32768)) {
            try { tool.request(file); } catch (...) { tool.log("Invalid file"); }
        }
        DragFinish(drop);
        return 0;
    } else if (msg==WM_NCHITTEST && doc.picking) {
        return HTCLIENT;
    }
    return DefSubclassProc(h,msg,wp,lp);
}

const char* webCall(ZionJSWindow*,const char* method,const char* args,void* context) {
    auto& doc=*static_cast<Preview*>(context);
    try {
        std::string key(method);
        if (&doc==&tool.panel) {
            Json data(cJSON_Parse(args),cJSON_Delete);
            auto index=cJSON_GetObjectItemCaseSensitive(data.get(),"index");
            int n=cJSON_IsNumber(index)?index->valueint:0;
            auto value=cJSON_GetObjectItemCaseSensitive(data.get(),"value");
            std::string text=cJSON_IsString(value)?value->valuestring:"";
            if (key=="settings") {
                tool.reply=tool.settings();
                return tool.reply.c_str();
            }
            if (key=="styles") {
                tool.styleMode=(text=="rules" || text=="computed") ? text : "";
                tool.lastStyles.clear();
                tool.nextStyles=0;
            }
            if (key=="hover") tool.hover=n;
            if (key=="openSource") tool.openFile=text;
            if (key=="edit" && tool.live && !tool.loading) tool.edits.emplace_back(args);
            if (key=="execute" && !text.empty()) {
                if (tool.live && !tool.loading && tool.scripts.size()<32) tool.scripts.push_back(text);
                else tool.result("error","No ready preview");
            }
            if (key=="language" && (text=="zh_CN" || text=="en_US")) {
                tool.targetLanguage=text;
                tool.changeLanguage=true;
            }
            if (key=="theme" && !text.empty() && text.find_first_not_of(
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos) {
                tool.targetTheme=text;
                tool.changeTheme=true;
            }
            if (key=="attributes" && tool.live && n>0 && size_t(n)<=tool.live->nodes.size()) {
                std::string attrs="{";
                for (auto a:tool.live->nodes[n-1].attributes()) {
                    if (attrs.size()>1) attrs+=",";
                    attrs+=quote(pugi::as_utf8(a.name()))+":"+quote(pugi::as_utf8(a.value()));
                }
                tool.reply=attrs+"}";
                return tool.reply.c_str();
            }
            if (key=="open") tool.open=true;
            if (key=="reload" && !tool.entry.empty()) tool.reloadAt=GetTickCount64();
            if (key=="pick") tool.pick=true;
            if (key=="inspect") {
                auto id=cJSON_GetObjectItemCaseSensitive(data.get(),"instance");
                tool.instance=cJSON_IsNumber(id)?id->valueint:0;
                tool.inspect=n;
            }
            if (key=="watch") tool.watching=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(data.get(),"enabled"));
            if (key=="source" && tool.live) {
                tool.reply=quote(tool.live->source(n));
                return tool.reply.c_str();
            }
            return "true";
        }
        if (key=="host.info") {
            tool.reply="{\"answer\":42,\"cache\":\"memory\",\"pid\":"+std::to_string(GetCurrentProcessId())+"}";
            return tool.reply.c_str();
        }
        if (key=="demo.language") {
            Json language(cJSON_Parse(args),cJSON_Delete);
            if (cJSON_IsString(language.get()) && zionjsSetTranslateLanuage(language->valuestring)) {
                tool.targetLanguage=language->valuestring;
                return "true";
            }
        }
        if (!doc.replies.empty()) {
            Json data(cJSON_Parse(doc.replies.c_str()),cJSON_Delete);
            if (auto value=cJSON_GetObjectItemCaseSensitive(data.get(),method)) {
                std::unique_ptr<char,decltype(&cJSON_free)> result(cJSON_PrintUnformatted(value),cJSON_free);
                if (result) { tool.reply=result.get(); return tool.reply.c_str(); }
            }
        }
        tool.log("No mock · "+key);
    } catch (...) { tool.log("Web callback failed"); }
    return "{\"ok\":false}";
}

void console(ZionJSWindow*,int,const char* source,int,const char* message,void* context) {
    if (context==&tool.panel) tool.log(std::string("DevTools · ")+source+" "+message);
    else if (context==tool.live.get() || context==tool.loading.get()) tool.result(source,message);
}
void framework(int level,const char* source,int line,const char* text,void*) {
    if (level>=ZIONJS_LOG_WARNING)
        tool.log(std::string(source)+"("+std::to_string(line)+") "+text);
}
void create(Preview& doc,bool debug) {
    auto entry=doc.file.u8string();
    ZionJSWindowOptions opts{};
    opts.size=sizeof(opts);
    opts.entry=entry.c_str();
    opts.preview=1;
    opts.onWebCall=webCall;
    opts.onConsole=console;
    opts.opaque=&doc;
    int previous=zionjsIsDevToolsEnabled();
    zionjsEnableDevTools(debug);
    doc.window=zionjsCreateWindow(&opts);
    zionjsEnableDevTools(previous);
    if (!doc.window) throw std::runtime_error(zionjsGetLastError());
    doc.hwnd=static_cast<HWND>(zionjsGetHwnd(doc.window));
    if (!doc.hwnd || !SetWindowSubclass(doc.hwnd,proc,1,reinterpret_cast<DWORD_PTR>(&doc))) {
        zionjsDestroyWindow(doc.window);
        doc.hwnd=nullptr;
        throw std::runtime_error("Cannot attach to window");
    }
    DragAcceptFiles(doc.hwnd,TRUE);
}

void Tool::load() {
    reloadAt=0;
    started=GetTickCount64();
    loading=std::make_unique<Preview>();
    auto fixture=mock;
    if (fixture.empty()) {
        fixture=entry.parent_path()/L"mock.json";
        if (!fs::is_regular_file(fixture)) fixture.clear();
    }
    loading->load(entry,fixture);
    auto folder=entry.parent_path();
    for (auto lang:{"en_US","zh_CN"}) {
        auto name=std::string(lang)+".xml";
        for(auto dir:{folder,folder.parent_path()/L"lang",bin/L"tests"}) {
            auto table=dir/name;
            if(fs::is_regular_file(table) && zionjsLoadTranslateTable(table.u8string().c_str())) break;
        }
    }
    zionjsSetTranslateLanuage(targetLanguage.c_str());
    if (!fixture.empty()) log("Mock · "+fixture.u8string());
    if (!loading->replies.empty()) {
        Json data(cJSON_ParseWithOpts(loading->replies.c_str(),nullptr,1),cJSON_Delete);
        if (!cJSON_IsObject(data.get())) throw std::runtime_error("Expected a JSON object in "+fixture.u8string());
        auto bootstrap=cJSON_GetObjectItemCaseSensitive(data.get(),"getBootstrap");
        if (bootstrap && !cJSON_HasObjectItem(bootstrap,"strings")) {
            cJSON_DeleteItemFromObjectCaseSensitive(bootstrap,"language");
            cJSON_AddStringToObject(bootstrap,"language",targetLanguage.c_str());
            auto strings=zionjsGetTranslateTable(targetLanguage.c_str());
            if (strings) cJSON_AddItemToObject(bootstrap,"strings",cJSON_Parse(strings));
        }
        std::unique_ptr<char,decltype(&cJSON_free)> result(cJSON_PrintUnformatted(data.get()),cJSON_free);
        if (result) loading->replies=result.get();
    }
    create(*loading,true);
}

// Only the inspector can request this operation. Resolve the current XML
// or a template or stylesheet under this preview's resource roots, never a command.
void Tool::openSource() {
    std::string name;
    name.swap(openFile);
    if (!live) return;
    fs::path file=live->file;
    if (name!="xml") {
        auto path=fs::u8path(name);
        bool shared=name.rfind("zionjs/",0)==0;
        bool css=path.extension()==L".css";
        if (name.find_first_of(":\\")!=std::string::npos || path.has_root_path() ||
            (!css && path.extension()!=L".zut"))
            throw std::runtime_error("Invalid source path");
        auto folder=shared ? bin : live->file.parent_path();
        auto base=shared ? folder/L"zionjs" : folder;
        if (!css) base/=L"components";
        file=fs::canonical(folder/path);
        auto relative=file.lexically_relative(fs::canonical(base));
        if (relative.empty() || *relative.begin()==L".." || file.extension()!=path.extension())
            throw std::runtime_error("Invalid source path");
    }
    if (!fs::is_regular_file(file)) throw std::runtime_error("Source file unavailable");
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC;
    info.hwnd=panel.hwnd;
    info.lpFile=file.c_str();
    info.nShow=SW_SHOWNORMAL;
    info.lpVerb=L"edit";
    if (!ShellExecuteExW(&info)) {
        info.lpVerb=L"open";
        if (!ShellExecuteExW(&info)) status("No editor associated · "+file.u8string());
    }
}

void Tool::targetCommands() {
    if (hover>=0) {
        live->evaluate("ZionDevTools.hover("+std::to_string(hover)+")");
        hover=-1;
    }
    if (changeLanguage) {
        changeLanguage=false;
        if (zionjsSetTranslateLanuage(targetLanguage.c_str())) {
            auto table=zionjsGetTranslateTable(targetLanguage.c_str());
            if (table) {
                auto data="{\"language\":"+quote(targetLanguage)+",\"strings\":"+table+"}";
                zionjsPostToWeb(live->window,"onLangChanged",data.c_str());
            }
            changeTheme=!targetTheme.empty();
        } else status(zionjsGetLastError());
    } else if (changeTheme) {
        changeTheme=false;
        auto applied=live->evaluate("ZionDevTools.theme("+quote(targetTheme)+")");
        if (applied!=targetTheme) status("Theme unavailable · "+targetTheme);
    }
    while (!edits.empty()) {
        auto request=std::move(edits.front());
        edits.pop_front();
        auto reply=live->evaluate("ZionDevTools.edit(JSON.parse("+quote(request)+"))");
        if (!reply.empty() && reply.front()=='{') post("edited",reply);
        nextStyles=0;
    }
    while (!scripts.empty()) {
        auto code=std::move(scripts.front());
        scripts.pop_front();
        result("input",code);
        auto json=live->evaluate("ZionDevTools.execute("+quote(code)+")");
        Json data(cJSON_Parse(json.c_str()),cJSON_Delete);
        auto kind=cJSON_GetObjectItemCaseSensitive(data.get(),"kind");
        auto text=cJSON_GetObjectItemCaseSensitive(data.get(),"text");
        if (cJSON_IsString(kind) && cJSON_IsString(text)) result(kind->valuestring,text->valuestring);
        else result("error","Preview did not return a result");
        live->evaluate("ZionDevTools.refresh()");
    }
}

void Tool::tick() {
    if (!panel.hwnd) return;
    retired.erase(std::remove_if(retired.begin(),retired.end(),[](const auto& x){return !x->hwnd;}),retired.end());
    if (open) { open=false; choose(); }
    if (!openFile.empty()) openSource();
    if (watch.changed() && watching) reloadAt=GetTickCount64()+220;
    if (live && !live->hwnd) {
        edits.clear();
        scripts.clear();
        live.reset();
        status("Preview closed · Reload to reopen");
    }
    if (loading) {
        if (reloadAt && GetTickCount64()>=reloadAt) {
            dispose(loading);
        } else if (!loading->hwnd) {
            loading.reset();
            status("Preview failed · "+std::string(zionjsGetLastError()));
        } else if (loading->evaluate("!!window.__zionjsReady")=="true") {
            if (loading->evaluate("typeof window.ZionDevTools")!="object")
                throw std::runtime_error("Missing developer probe");
            RECT r{};
            bool replace=live && live->hwnd && GetWindowRect(live->hwnd,&r);
            if (replace) {
                if (live->file==loading->file) {
                    auto tabs=live->evaluate("ZionDevTools.tabState()");
                    if (!tabs.empty()) loading->evaluate("ZionDevTools.restore(JSON.parse("+quote(tabs)+"))");
                }
                SetWindowPos(loading->hwnd,nullptr,r.left,r.top,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
            } else position(loading->hwnd);
            if (replace) {
                SetWindowPos(loading->hwnd,live->hwnd,0,0,0,0,
                    SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
            } else ShowWindow(loading->hwnd,SW_SHOWNOACTIVATE);
            dispose(live);
            edits.clear();
            scripts.clear();
            live=std::move(loading);
            lastStyles.clear();
            nextStyles=0;
            changeTheme=!targetTheme.empty();
            hover=-1;
            post("document","{\"file\":"+quote(live->file.u8string())+",\"nodes\":"+live->tree+"}");
            status("Loaded · "+std::to_string(GetTickCount64()-started)+" ms · "+live->file.u8string());
        } else if (GetTickCount64()-started>10000) throw std::runtime_error("Preview timed out");
    }
    if (!loading && reloadAt && GetTickCount64()>=reloadAt) load();
    if (live && live->hwnd) {
        targetCommands();
        if (pick) live->evaluate("ZionDevTools.pick(!ZionDevTools.picking())");
        if (inspect && live->evaluate("ZionDevTools.inspect("+std::to_string(inspect)+","+std::to_string(instance)+")")!="true")
            status("No visible instance for this XML node");
        auto json=live->evaluate("ZionDevTools.drain()");
        if (!json.empty() && json[0]=='{') {
            live->picking=json.find("\"picking\":true")!=std::string::npos;
            post("batch",json);
            if (json.find("\"selection\":null")==std::string::npos) nextStyles=0;
        }
        // Large CSS snapshots never enter the high-frequency event queue.
        if (!styleMode.empty() && GetTickCount64()>=nextStyles) {
            nextStyles=GetTickCount64()+300;
            auto styles=live->evaluate("ZionDevTools.styles("+quote(styleMode)+")");
            if (styles!=lastStyles && !styles.empty() && styles[0]=='{') {
                post("styles",styles);
                lastStyles=std::move(styles);
            }
        }
    }
    pick=false;
    inspect=0;
    if (!output.empty()) {
        std::string data="[";
        for (auto& item:output) { if(data.size()>1) data+=","; data+=item; }
        output.clear();
        post("console",data+"]");
    }
    if (!messages.empty()) {
        std::string data="[";
        for (auto& msg:messages) { if(data.size()>1) data+=","; data+=quote(msg); }
        messages.clear();
        post("log",data+"]");
    }
}

void CALLBACK tick(HWND,UINT,UINT_PTR,DWORD) {
    if (tool.busy) return;
    tool.busy=true;
    try { tool.tick(); }
    catch (const std::exception& e) { tool.dispose(tool.loading); tool.status(e.what()); }
    tool.busy=false;
}
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    try {
        wchar_t path[32768]{};
        GetModuleFileNameW(nullptr,path,32768);
        tool.bin=fs::path(path).parent_path();
        int argc=0;
        auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        fs::path file;
        for(int i=1;i<argc;++i) {
            std::wstring arg=argv[i];
            if(arg==L"--mock" && i+1<argc) tool.mock=fs::absolute(argv[++i]);
            else file=fs::absolute(arg);
        }
        LocalFree(argv);
        if (file.empty()) file=tool.bin/L"tests/gallary.xml";
        ZionJSLogOptions log{ZIONJS_LOG_WARNING,framework,nullptr};
        zionjsSetLogOptions(&log);
        tool.panel.file=tool.bin/L"zdevtools/inspector.xml";
        create(tool.panel,false);
        zionjsShowWindow(tool.panel.window);
        tool.request(file);
        auto timer=SetTimer(nullptr,0,32,tick);
        if(!timer) throw std::runtime_error("Cannot start monitor");
        while (tool.panel.hwnd) {
            int result=zionjsRunLoop();
            if (result==0) break;
            if (!tool.panel.hwnd) throw std::runtime_error(zionjsGetLastError());
            tool.status(zionjsGetLastError());
        }
        KillTimer(nullptr,timer);
        if(tool.live && tool.live->hwnd) zionjsDestroyWindow(tool.live->window);
        if(tool.loading && tool.loading->hwnd) zionjsDestroyWindow(tool.loading->window);
        zionjsSetLogOptions(nullptr);
        return 0;
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
        return 1;
    }
}
