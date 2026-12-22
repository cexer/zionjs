#pragma once
#include "preview.h"
#include "debug_load.h"
#include "wke.h"
#include <map>
#include <set>
struct lua_Debug;
struct cJSON;

class ZionJSSources {
public:
    void connect(Preview& panel, Preview& target);
    struct Reload {
        ZionJSDebugLoad load{};
        ZionJSSources& owner;
        Reload(ZionJSSources& owner,Preview& next);
        ~Reload();
    };
    bool targets(Preview& doc) const {return target==&doc && view;}
    bool waitingForStatement() const {return waiting;}
    void disconnect(bool notify=true);
    bool paused() const { return jsPaused || luaPaused; }
    bool enabled() const { return view!=nullptr; }
    void resume();
    void forwardKey(UINT message,WPARAM key,LPARAM flags);
    void replay();
    bool replayRequested=false;
    std::string command(const std::string& key, cJSON* data);
private:
    Preview* panel=nullptr;
    Preview* target=nullptr;
    wkeWebView* view=nullptr;
    decltype(&wkeSendToDevTools) send=nullptr;
    decltype(&wkeDetachDevTools) detach=nullptr;
    bool jsPaused=false,luaPaused=false,waiting=false;
    Preview* nextTarget=nullptr;
    int awaiting=0;
    std::set<std::pair<std::string,int>> jsStops;
    void attach(Preview& doc,wkeWebView* w,lua_State* L);
    void publishFiles(Preview& doc,lua_State* L);
    bool prepare(wkeWebView*,void*,lua_State*,const std::string&);
    void beforeCommand(const std::string& json);
    std::map<std::string,std::string> files;
    std::set<std::pair<std::string,int>> stops;
    std::string step;
    int stepDepth=0;
    lua_State* pausedState=nullptr;
    std::string variable(cJSON* data);
    void post(const char* name,const std::string& data);
    static void WKE_CALL receive(wkeWebView*,void*,const char*);
    static void line(lua_State*,lua_Debug*);
    void trace(lua_State*);
};
