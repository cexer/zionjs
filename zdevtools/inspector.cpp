#include "preview.h"
#include "../src/base/component_root.h"
#include "sources.h"
#include "cJSON.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <deque>
#include <stdexcept>

#ifdef ZIONJS_BUILD
#include "window.h"
#include "base/resources.h"
#endif

using Json=std::unique_ptr<cJSON,decltype(&cJSON_Delete)>;
struct ZionJSInspector {
    ZionJSSources sources;
    bool debugRequested=false, refreshAttached=false;
    bool attached=false, pendingTarget=false, closePending=false;
    static constexpr UINT_PTR timerId=0x5a44;
    fs::path ini;
    ZionJSInspector() {
        wchar_t path[32768]{};
        GetModuleFileNameW(nullptr,path,32768);
        ini=fs::path(path).parent_path()/L"zdevtools.ini";
    }
    int setting(const wchar_t* name,int fallback=0) const {
        return static_cast<int>(GetPrivateProfileIntW(L"Inspector",name,fallback,ini.c_str()));
    }
    void save(const wchar_t* key,int value) const {
        WritePrivateProfileStringW(L"Inspector",key,std::to_wstring(value).c_str(),ini.c_str());
    }
    void remember(HWND h) const {
        WINDOWPLACEMENT wp{sizeof(wp)};
        if (!GetWindowPlacement(h,&wp)) return;
        auto r=wp.rcNormalPosition;
        save(L"left",r.left);
        save(L"top",r.top);
        save(L"width",r.right-r.left);
        save(L"height",r.bottom-r.top);
    }
    void restore(HWND h) const {
        WINDOWPLACEMENT wp{sizeof(wp)};
        if (!GetWindowPlacement(h,&wp)) return;
        auto& r=wp.rcNormalPosition;
        int width=setting(L"width"), height=setting(L"height");
        if (width<100 || height<100 || width>32768 || height>32768) return;
        int x=std::clamp(setting(L"left"),-100000,100000);
        int y=std::clamp(setting(L"top"),-100000,100000);
        r={x,y,x+width,y+height};
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&info)) return;
        auto area=info.rcWork;
        OffsetRect(&area,info.rcMonitor.left-area.left,info.rcMonitor.top-area.top);
        LONG w=std::min<LONG>(width,area.right-area.left);
        LONG ht=std::min<LONG>(height,area.bottom-area.top);
        r.left=std::clamp(r.left,area.left,area.right-w);
        r.top=std::clamp(r.top,area.top,area.bottom-ht);
        r.right=r.left+w;
        r.bottom=r.top+ht;
        wp.showCmd=SW_HIDE;
        SetWindowPlacement(h,&wp);
    }
    void showPanel();
    void pump();
    void publish() {
        post("document","{\"file\":"+quote(live->file.u8string())+",\"nodes\":"+live->tree+"}");
    }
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
    static constexpr const char* dividers[] = {
        "treeSplit","propertySplit","streamSplit","fileSplit","infoSplit","stackSplit","stopsSplit"
    };
    std::string settings() const {
        std::string themes="[";
        for (const auto& item:fs::directory_iterator(bin/L"zionjs/themes")) {
            if (item.path().extension()!=L".css" || !item.is_regular_file()) continue;
            if (themes.size()>1) themes+=",";
            themes+=quote(item.path().stem().u8string());
        }
        std::string json="{\"os\":"+quote(languages())+",\"themes\":"+themes+
            "],\"attached\":"+(attached?"true":"false");
        for (auto key:dividers)
            json+=","+quote(key)+":"+std::to_string(setting(pugi::as_wide(key).c_str()));
        return json+"}";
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
        SetWindowPos(next,nullptr,left,area.top,0,0,flags);
    }
    void tick();
    void load();
};

namespace {

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR context) {
    auto& doc=*reinterpret_cast<Preview*>(context);
    auto& tool=*doc.inspector;
    if (&doc==&tool.panel) {
        // A host with its own GetMessage loop has no ZionJS loop to reap WM_CLOSE.
        if (msg==WM_CLOSE && tool.sources.paused()) {
            tool.sources.resume();
            tool.closePending=true;
            return 0;
        }
        if (tool.attached && msg==WM_CLOSE) {
            if (tool.busy) tool.closePending=true;
            else zionjsDestroyWindow(doc.window);
            return 0;
        }
        if (msg==WM_TIMER && wp==ZionJSInspector::timerId) { tool.pump(); return 0; }
        if (msg==WM_DESTROY) {
            tool.sources.disconnect(false);
            KillTimer(h,ZionJSInspector::timerId);
            tool.remember(h);
        }
    } else if (msg==WM_KEYDOWN && wp=='R' && (GetKeyState(VK_CONTROL)&0x8000) &&
               !(GetKeyState(VK_SHIFT)&0x8000) && !(GetKeyState(VK_MENU)&0x8000)) {
        if (!(lp & (1L<<30)) && !tool.sources.paused()) tool.reloadAt=GetTickCount64();
        return 0;
    } else if (msg==WM_KEYDOWN && wp==VK_F12) {
        if (IsIconic(tool.panel.hwnd)) ShowWindow(tool.panel.hwnd,SW_RESTORE);
        SetForegroundWindow(tool.panel.hwnd);
        return 0;
    }
    if (msg==WM_NCDESTROY) {
        RemoveWindowSubclass(h,proc,id);
        doc.hwnd=nullptr;
        if (&doc==&tool.panel) {
            if (!tool.attached) zionjsQuitLoop();
#ifdef ZIONJS_BUILD
            else if (tool.live && !tool.live->window->closing()) {
                try { tool.live->evaluate("ZionDevTools.detach()"); } catch (...) {}
            }
#endif
        }
    } else if (msg==WM_DROPFILES) {
        auto drop=reinterpret_cast<HDROP>(wp);
        wchar_t file[32768]{};
        if (!tool.attached && DragQueryFileW(drop,0,file,32768)) {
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
    auto& tool=*doc.inspector;
    try {
        std::string key(method);
        if (&doc==&tool.panel) {
            Json data(cJSON_Parse(args),cJSON_Delete);
            auto index=cJSON_GetObjectItemCaseSensitive(data.get(),"index");
            int n=cJSON_IsNumber(index)?index->valueint:0;
            auto value=cJSON_GetObjectItemCaseSensitive(data.get(),"value");
            std::string text=cJSON_IsString(value)?value->valuestring:"";
            if (key=="debug.stop") {
                tool.debugRequested=false;
                if (tool.sources.paused()) tool.sources.resume();
                if (!tool.busy) tool.sources.disconnect();
                return "true";
            }
            if (key=="debug.start") {
                tool.debugRequested=true;
                return "true";
            }
            if (key.rfind("debug.",0)==0) {
                tool.reply=tool.sources.command(key,data.get());
                return tool.reply.c_str();
            }
            if (key=="settings") {
                tool.reply=tool.settings();
                return tool.reply.c_str();
            }
            if (key=="split" && n>0 && n<=8192 &&
                    std::find(std::begin(tool.dividers),std::end(tool.dividers),text)!=std::end(tool.dividers))
                tool.save(fs::u8path(text).c_str(),n);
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
            if (!tool.attached && key=="open") tool.open=true;
            if (key=="reload" && !tool.sources.paused()) {
                if (tool.attached) tool.refreshAttached=true;
                else if (!tool.entry.empty()) tool.reloadAt=GetTickCount64();
            }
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
    auto& tool=*static_cast<Preview*>(context)->inspector;
    if (context==&tool.panel) tool.log(std::string("DevTools · ")+source+" "+message);
    else if (context==tool.live.get() || context==tool.loading.get()) tool.result(source,message);
}
#ifndef ZIONJS_BUILD
void framework(int level,const char* source,int line,const char* text,void* context) {
    auto& tool=*static_cast<ZionJSInspector*>(context);
    if (level>=ZIONJS_LOG_WARNING)
        tool.log(std::string(source)+"("+std::to_string(line)+") "+text);
}
#endif
void create(ZionJSInspector& tool,Preview& doc,bool debug) {
    doc.inspector=&tool;
    auto entry=doc.file.u8string();
    ZionJSPreviewOptions preview{};
    auto& opts=preview.options;
    opts.size=sizeof(opts);
    opts.entry=entry.c_str();
    opts.preview=1;
    opts.onWebCall=webCall;
    opts.onConsole=console;
    opts.opaque=&doc;
    int previous=zionjsIsDevToolsEnabled();
    zionjsEnableDevTools(debug);
    if (debug && tool.live && tool.live->file==doc.file && tool.sources.enabled()) {
        ZionJSSources::Reload reload(tool.sources,doc);
        if (reload.load.context) {
            preview.load=reload.load;
            opts.size=sizeof(preview);
        }
        doc.window=zionjsCreateWindow(&opts);
        if (!doc.window) doc.hwnd=nullptr;
    } else doc.window=zionjsCreateWindow(&opts);
    zionjsEnableDevTools(previous);
    if (!doc.window) throw std::runtime_error(zionjsGetLastError());
    doc.hwnd=static_cast<HWND>(zionjsGetHwnd(doc.window));
    if (!doc.hwnd || !SetWindowSubclass(doc.hwnd,proc,1,reinterpret_cast<DWORD_PTR>(&doc))) {
        zionjsDestroyWindow(doc.window);
        doc.hwnd=nullptr;
        throw std::runtime_error("Cannot attach to window");
    }
    if (!tool.attached) DragAcceptFiles(doc.hwnd,TRUE);
}
}

void ZionJSInspector::showPanel() {
    panel.file=bin/L"zionjs/devtools/inspector.xml";
    create(*this,panel,false);
    restore(panel.hwnd);
    if (!SetTimer(panel.hwnd,timerId,32,nullptr) || !zionjsShowWindow(panel.window)) {
        zionjsDestroyWindow(panel.window);
        throw std::runtime_error("Cannot show inspector");
    }
}

void ZionJSInspector::load() {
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
    create(*this,*loading,true);
    started=GetTickCount64(); // Template debugging may have paused during creation.
}

// Only the inspector can request this operation. Resolve the current XML
// or a template or stylesheet under this preview's resource roots, never a command.
void ZionJSInspector::openSource() {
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
        auto app=live->file.parent_path();
        auto folder=shared ? bin : app;
        if (name.rfind("zionjs/components/",0)==0)
            folder=ZResources::standardRoot(app,bin);
        auto base=shared ? folder/L"zionjs" : folder;
        if (!css && (shared || path.has_parent_path())) base/=L"components";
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

void ZionJSInspector::targetCommands() {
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

void ZionJSInspector::tick() {
    if (!panel.hwnd) return;
    if (sources.paused()) {
        if (loading) started=GetTickCount64();
        return;
    }
    if (!debugRequested && sources.enabled()) sources.disconnect();
    if (sources.replayRequested) { sources.replay(); return; }
    retired.erase(std::remove_if(retired.begin(),retired.end(),[](const auto& x){return !x->hwnd;}),retired.end());
    if (open) { open=false; choose(); }
    if (!openFile.empty()) openSource();
    if (!attached && watch.changed() && watching) reloadAt=GetTickCount64()+220;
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
            if (!sources.targets(*loading)) sources.disconnect();
            else loading->evaluate("$(document).triggerHandler('zion-prepare-scripts')");
            dispose(live);
            edits.clear();
            scripts.clear();
            live=std::move(loading);
            lastStyles.clear();
            nextStyles=0;
            changeTheme=!targetTheme.empty();
            hover=-1;
            publish();
            status("Loaded · "+std::to_string(GetTickCount64()-started)+" ms · "+live->file.u8string());
        } else if (GetTickCount64()-started>10000) throw std::runtime_error("Preview timed out");
    }
    if (!attached && !loading && reloadAt && GetTickCount64()>=reloadAt) load();
    if (loading && sources.targets(*loading)) return;
    if (live && live->hwnd) {
#ifdef ZIONJS_BUILD
        if (refreshAttached && !pendingTarget) {
            refreshAttached=false;
            ZionJSSources::Reload reload(sources,*live);
            ZionJSLoadScope scope(reload.load.context ? &reload.load : nullptr);
            if (!reload.load.context) sources.disconnect();
            const auto& xml=live->window->reloadDocument();
            live->nodes.clear();
            live->tree.clear();
            live->parse(xml);
            scripts.clear();
            edits.clear();
            lastStyles.clear();
            pendingTarget=true;
        }
#endif
        if (pendingTarget) {
            if (live->evaluate("typeof window.ZionDevTools")!="object") return;
            pendingTarget=false;
            if (sources.enabled()) live->evaluate("$(document).triggerHandler('zion-prepare-scripts')");
            publish();
            post("status",quote(live->file.u8string()));
        }
        if (debugRequested && !sources.enabled() && !loading) {
            try {
                sources.connect(panel,*live);
                live->evaluate("$(document).triggerHandler('zion-prepare-scripts')");
            }
            catch (const std::exception& e) {
                debugRequested=false;
                post("debug.end",quote(e.what()));
            }
        }
        if (sources.waitingForStatement()) return;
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

void ZionJSInspector::pump() {
    if (busy) return;
    busy=true;
    try { tick(); }
    catch (const std::exception& e) { dispose(loading); status(e.what()); }
    busy=false;
    if (closePending && panel.hwnd && !sources.paused()) {
        closePending=false;
        PostMessageW(panel.hwnd,WM_CLOSE,0,0);
    }
}

#ifdef ZIONJS_BUILD
bool ZionJSWindow::requestDevReload() {
    if (!inspectorWindow()) return false;
    if (!inspector_->sources.paused()) inspector_->refreshAttached=true;
    return true;
}

void ZionJSWindow::openDevTools() {
    if (!document_->debug()) throw std::runtime_error("Enable DevTools before creating the window");
    if (auto existing=inspectorWindow()) {
        if (IsIconic(existing->hwnd())) ShowWindow(existing->hwnd(),SW_RESTORE);
        SetForegroundWindow(existing->hwnd());
        return;
    }
    inspector_=std::make_shared<ZionJSInspector>();
    auto& tool=*inspector_;
    tool.bin=ZResources::moduleDir();
    tool.attached=tool.pendingTarget=true;
    tool.live=std::make_unique<Preview>();
    tool.live->file=document_->debugPath();
    tool.live->parse(document_->debugXml());
    tool.live->window=this;
    tool.live->hwnd=hwnd();
    tool.showPanel();
}

ZionJSWindow* ZionJSWindow::inspectorWindow() const {
    return inspector_ && inspector_->panel.hwnd ? inspector_->panel.window : nullptr;
}

void ZionJSWindow::forwardConsole(const char* source,const char* text) {
    if (inspectorWindow()) inspector_->result(source,text);
}
#else
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    ZionJSInspector tool;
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
        ZionJSLogOptions log{ZIONJS_LOG_WARNING,framework,&tool};
        zionjsSetLogOptions(&log);
        tool.showPanel();
        if (!file.empty()) tool.request(file);
        while (tool.panel.hwnd) {
            int result=zionjsRunLoop();
            if (result==0) break;
            if (!tool.panel.hwnd) throw std::runtime_error(zionjsGetLastError());
            tool.status(zionjsGetLastError());
        }
        if(tool.live && tool.live->hwnd) zionjsDestroyWindow(tool.live->window);
        if(tool.loading && tool.loading->hwnd) zionjsDestroyWindow(tool.loading->window);
        zionjsSetLogOptions(nullptr);
        return 0;
    } catch (const std::exception& e) {
        OutputDebugStringA(e.what());
        return 1;
    }
}
#endif
