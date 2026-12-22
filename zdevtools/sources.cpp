#include "sources.h"
#include <commctrl.h>
#include "cJSON.h"
#include <stdexcept>
#include <algorithm>
#include <sstream>
#include <cmath>
extern "C" {
#include "lauxlib.h"
#include "luajit.h"
}

namespace {
thread_local ZionJSSources* tracing=nullptr;
const char* field(cJSON* data,const char* name) {
    auto v=cJSON_GetObjectItemCaseSensitive(data,name);
    return cJSON_IsString(v)?v->valuestring:"";
}

// The paused engine is running a nested pump. Do not enter the inspected
// view again from a repaint, input event or close request.
LRESULT CALLBACK guard(HWND h,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR ptr) {
    auto& sources=*reinterpret_cast<ZionJSSources*>(ptr);
    if (msg==WM_NCDESTROY) {
        RemoveWindowSubclass(h,guard,id);
        sources.disconnect();
    } else if (sources.paused()) {
        if ((msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) &&
            (wp==VK_F5 || wp==VK_F9 || wp==VK_F10 || wp==VK_F11)) {
            sources.forwardKey(msg,wp,lp);
            return 0;
        }
        if (msg==WM_CLOSE) {
            sources.resume();
            PostMessageW(h,WM_CLOSE,0,0);
            return 0;
        }
        if (msg==WM_TIMER || (msg>=WM_MOUSEFIRST && msg<=WM_MOUSELAST) ||
            (msg>=WM_KEYFIRST && msg<=WM_KEYLAST)) return 0;
    }
    return DefSubclassProc(h,msg,wp,lp);
}

std::string describe(lua_State* L,int index) {
    switch (lua_type(L,index)) {
    case LUA_TSTRING: return std::string(lua_tostring(L,index)).substr(0,500);
    case LUA_TNUMBER: return lua_tostring(L,index);
    case LUA_TBOOLEAN: return lua_toboolean(L,index)?"true":"false";
    default: return lua_typename(L,lua_type(L,index));
    }
}
}

void ZionJSSources::post(const char* name,const std::string& data) {
    if (panel && panel->hwnd) zionjsPostToWeb(panel->window,name,data.c_str());
}

void ZionJSSources::connect(Preview& ui,Preview& doc) {
    if (view) return;
    panel=&ui;
    attach(doc,zionjsGetWebView(doc.window),zionjsGetLuaState(doc.window));
}
void ZionJSSources::attach(Preview& doc,wkeWebView* w,lua_State* L) {
    auto module=GetModuleHandleW(L"wke.dll");
    auto attach=reinterpret_cast<decltype(&wkeAttachDevTools)>(GetProcAddress(module,"wkeAttachDevTools"));
    send=reinterpret_cast<decltype(send)>(GetProcAddress(module,"wkeSendToDevTools"));
    detach=reinterpret_cast<decltype(detach)>(GetProcAddress(module,"wkeDetachDevTools"));
    if (!attach || !send || !detach) throw std::runtime_error("WKE 1.3.1.5 required");
    if (!L || !w || !attach(w,receive,this)) throw std::runtime_error("Another debugger is attached");
    view=w;
    target=&doc;
    if (!SetWindowSubclass(doc.hwnd,guard,UINT_PTR(this),DWORD_PTR(this))) {
        disconnect();
        throw std::runtime_error("Cannot guard target");
    }
    files.clear();
    publishFiles(doc,L);
}
void ZionJSSources::publishFiles(Preview& doc,lua_State* L) {
    std::string names="[";
    lua_getfield(L,LUA_REGISTRYINDEX,"zion.files");
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        auto name=lua_tostring(L,-2);
        files[name]=lua_tostring(L,-1);
        if (names.size()>1) names+=",";
        names+=quote(name);
        lua_pop(L,1);
    }
    lua_pop(L,1);
    std::map<std::string,std::set<int>> lines;
    lua_getfield(L,LUA_REGISTRYINDEX,"zion.lines");
    lua_pushnil(L);
    while (lua_next(L,-2)) {
        lua_getfield(L,-1,"file");
        std::string file=lua_tostring(L,-1);
        lua_pop(L,1);
        lua_pushnil(L);
        while (lua_next(L,-2)) {
            if (lua_type(L,-2)==LUA_TNUMBER) lines[file].insert(int(lua_tointeger(L,-1)));
            lua_pop(L,1);
        }
        lua_pop(L,1);
    }
    lua_pop(L,1);
    std::string lua="{";
    for (auto& file:lines) {
        if (lua.size()>1) lua+=",";
        lua+=quote(file.first)+":{";
        for (int n:file.second) {
            if (lua.back()!='{') lua+=",";
            lua+=quote(std::to_string(n))+":true";
        }
        lua+="}";
    }
    post("debug.files","{\"files\":"+names+"],\"path\":"+quote(doc.file.u8string())+
        ",\"xml\":"+quote(doc.file.filename().u8string())+",\"lua\":"+lua+"}}");
    if (!nextTarget) send(view,R"({"id":1,"method":"Debugger.enable"})");
}

void ZionJSSources::disconnect(bool notify) {
    if (!view) return;
    RemoveWindowSubclass(target->hwnd,guard,UINT_PTR(this));
    detach(view);
    if (notify) post("debug.closed","{}");
    view=nullptr;
    target=panel=nullptr;
    files.clear();
    stops.clear();
    jsStops.clear();
    waiting=jsPaused=luaPaused=replayRequested=false;
}

void ZionJSSources::forwardKey(UINT message,WPARAM key,LPARAM flags) {
    // Keep the paused WebView out of the keyboard path.
    if (panel && panel->hwnd) SendMessageW(panel->hwnd,message,key,flags);
}

void ZionJSSources::resume() {
    if (jsPaused) send(view,R"({"id":0,"method":"Debugger.resume"})");
    step.clear();
    stops.clear();
    luaPaused=false;
}

void WKE_CALL ZionJSSources::receive(wkeWebView*,void* context,const char* message) {
    auto& self=*static_cast<ZionJSSources*>(context);
    try {
        if (self.awaiting) {
            if (strstr(message,"\"id\":-1}") || strstr(message,"\"id\":-1,")) {
                self.awaiting=strstr(message,"\"error\":")?-1:0;
            }
            return;
        }
        if (strstr(message,"{\"method\":\"Debugger.paused\"")==message) { self.jsPaused=true; self.waiting=false; }
        if (strstr(message,"{\"method\":\"Debugger.resumed\"")==message) self.jsPaused=false;
        self.post("debug.protocol",message);
    } catch (...) { self.resume(); }
}

std::string ZionJSSources::command(const std::string& key,cJSON* data) {
    if (!view) return "false";
    if (key=="debug.variable" && luaPaused && pausedState) return variable(data);
    if (key=="debug.file") {
        auto it=files.find(field(data,"value"));
        return it==files.end()?"null":quote(it->second);
    }
    if (key=="debug.send") {
        auto json=field(data,"value");
        if (!send(view,json)) return "false";
        if (strstr(json,"\"method\":\"Debugger.pause\"")) waiting=true;
        return "true";
    }
    if (key=="debug.stops" || (key=="debug.replay" && !paused())) {
        stops.clear();
        jsStops.clear();
        auto list=cJSON_GetObjectItemCaseSensitive(data,"stops");
        cJSON* item;
        cJSON_ArrayForEach(item,list) {
            auto n=cJSON_GetObjectItemCaseSensitive(item,"line");
            if (cJSON_IsNumber(n)) {
                auto& points=cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item,"lua"))?stops:jsStops;
                points.emplace(field(item,"file"),n->valueint);
            }
        }
        replayRequested=key=="debug.replay";
        return "true";
    }
    if (key=="debug.continue" && luaPaused) {
        step=field(data,"value");
        luaPaused=false;
        return "true";
    }
    return "false";
}

namespace {
bool editableValue(lua_State* L) {
    int type=lua_type(L,-1);
    return type==LUA_TBOOLEAN || (type==LUA_TNUMBER && std::isfinite(lua_tonumber(L,-1))) ||
        (type==LUA_TSTRING && lua_objlen(L,-1)<=4096 && !memchr(lua_tostring(L,-1),0,lua_objlen(L,-1)));
}

std::string variableInfo(lua_State* L) {
    int type=lua_type(L,-1);
    bool editable=editableValue(L);
    auto text=type==LUA_TSTRING && editable ? std::string(lua_tostring(L,-1)) : describe(L,-1);
    return "{\"type\":"+quote(lua_typename(L,type))+",\"text\":"+quote(text)+
        ",\"editable\":"+(editable?"true":"false")+"}";
}

bool pushKey(lua_State* L,cJSON* part) {
    if (cJSON_IsString(part)) lua_pushstring(L,part->valuestring);
    else if (cJSON_IsNumber(part)) lua_pushnumber(L,part->valuedouble);
    else if (cJSON_IsBool(part)) lua_pushboolean(L,cJSON_IsTrue(part));
    else return false;
    return true;
}
}

// Resolve real stack slots or raw table fields only while this hook is stopped.
// Never run a metamethod or compile a hovered expression.
std::string ZionJSSources::variable(cJSON* data) {
    auto L=pausedState;
    struct Stack { lua_State* L; int top; ~Stack(){ lua_settop(L,top); } } stack{L,lua_gettop(L)};
    auto level=cJSON_GetObjectItemCaseSensitive(data,"level");
    std::string path=field(data,"name");
    lua_Debug ar{};
    if (!cJSON_IsNumber(level) || level->valueint<0 || level->valueint>=64 ||
        !lua_getstack(L,level->valueint,&ar) || !lua_getinfo(L,"S",&ar) ||
        strncmp(ar.source,"@component:",11) || path.empty() || path.size()>256 ||
        path.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")!=std::string::npos)
        return "null";
    auto dot=path.find('.');
    auto key=path.substr(0,dot);
    int slot=0;
    for (int j=1;j<=256;++j) {
        const char* local=lua_getlocal(L,&ar,j);
        if (!local) break;
        if (key==local) slot=j; // Last active declaration shadows outer locals.
        lua_pop(L,1);
    }
    if (slot) lua_getlocal(L,&ar,slot);
    else {
        lua_getinfo(L,"f",&ar);
        lua_getfenv(L,-1);
        lua_pushstring(L,key.c_str());
        lua_rawget(L,-2);
        if (lua_isnil(L,-1)) {
            // Bare XML attributes resolve through the template environment's this table.
            lua_pop(L,1);
            lua_pushliteral(L,"this");
            lua_rawget(L,-2);
            if (!lua_istable(L,-1)) return "null";
            lua_pushstring(L,key.c_str());
            lua_rawget(L,-2);
        }
    }
    while (dot!=std::string::npos) {
        if (!lua_istable(L,-1) || !lua_checkstack(L,3)) return "null";
        slot=0;
        auto start=dot+1;
        dot=path.find('.',start);
        key=path.substr(start,dot-start);
        lua_pushstring(L,key.c_str());
        lua_rawget(L,-2);
    }
    cJSON* child=nullptr;
    cJSON* part=nullptr;
    auto keys=cJSON_GetObjectItemCaseSensitive(data,"keys");
    if (cJSON_GetArraySize(keys)>16) return "null";
    cJSON_ArrayForEach(part,keys) {
        if (!lua_istable(L,-1) || !lua_checkstack(L,4)) return "null";
        slot=0;
        child=part;
        if (!pushKey(L,part)) return "null";
        lua_rawget(L,-2);
    }
    auto type=lua_type(L,-1);
    if (type==LUA_TNIL && !slot) return "null";
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(data,"children"))) {
        if (!lua_istable(L,-1)) return "null";
        std::string fields="[";
        lua_pushnil(L);
        while (lua_next(L,-2)) {
            std::string name;
            if (lua_type(L,-2)==LUA_TSTRING && !memchr(lua_tostring(L,-2),0,lua_objlen(L,-2)))
                name=quote(lua_tostring(L,-2));
            else if (lua_type(L,-2)==LUA_TNUMBER && std::isfinite(lua_tonumber(L,-2))) {
                std::ostringstream number;
                number.precision(17);
                number<<lua_tonumber(L,-2);
                name=number.str();
            } else if (lua_type(L,-2)==LUA_TBOOLEAN) name=lua_toboolean(L,-2)?"true":"false";
            if (!name.empty()) {
                if (fields.size()>1) fields+=",";
                fields+="{\"key\":"+name+",\"info\":"+variableInfo(L)+"}";
            }
            lua_pop(L,1);
        }
        return fields+"]";
    }
    auto pushField=[&] {
        if (child) pushKey(L,child);
        else lua_pushstring(L,key.c_str());
    };
    if (auto value=cJSON_GetObjectItemCaseSensitive(data,"value")) {
        if (!editableValue(L)) return "null";
        if (type==LUA_TNUMBER && cJSON_IsNumber(value) && std::isfinite(value->valuedouble))
            lua_pushnumber(L,value->valuedouble);
        else if (type==LUA_TBOOLEAN && cJSON_IsBool(value)) lua_pushboolean(L,cJSON_IsTrue(value));
        else if (type==LUA_TSTRING && cJSON_IsString(value)) lua_pushstring(L,value->valuestring);
        else return "null";
        if (slot) {
            if (!lua_setlocal(L,&ar,slot)) return "null";
            lua_pop(L,1);
            lua_getlocal(L,&ar,slot);
        } else {
            lua_remove(L,-2);
            pushField();
            lua_insert(L,-2);
            lua_rawset(L,-3);
            pushField();
            lua_rawget(L,-2);
        }
    }
    return variableInfo(L);
}

void ZionJSSources::line(lua_State* L,lua_Debug* ar) {
    if (ar->event==LUA_HOOKCOUNT) luaL_error(L,"template instruction budget exceeded");
    if (!tracing || ar->event!=LUA_HOOKLINE) return;
    int top=lua_gettop(L);
    try { tracing->trace(L); }
    catch (...) { tracing->resume(); }
    lua_settop(L,top);
}

void ZionJSSources::trace(lua_State* L) {
    lua_Debug frame{};
    if (!lua_getstack(L,0,&frame) || !lua_getinfo(L,"Sl",&frame) ||
        strncmp(frame.source,"@component:",11)!=0) return;
    lua_getfield(L,LUA_REGISTRYINDEX,"zion.lines");
    int maps=lua_gettop(L);
    auto location=[&](lua_Debug& ar,std::string& file) {
        lua_getfield(L,maps,ar.source);
        if (!lua_istable(L,-1)) { lua_pop(L,1); return 0; }
        lua_getfield(L,-1,"file");
        file=lua_tostring(L,-1);
        lua_rawgeti(L,-2,ar.currentline);
        int n=int(lua_tointeger(L,-1));
        lua_pop(L,3);
        return n;
    };
    std::string file;
    int n=location(frame,file);
    if (!n) return;
    int depth=0;
    lua_Debug ar{};
    while (lua_getstack(L,depth,&ar)) ++depth;
    bool hit=stops.count({file,n}) || step=="stepInto" ||
        (step=="stepOver" && depth<=stepDepth) || (step=="stepOut" && depth<stepDepth);
    if (!hit) return;
    stepDepth=depth;
    std::string frames="[";
    for (int i=0;i<depth && i<64;++i) {
        lua_getstack(L,i,&ar);
        lua_getinfo(L,"Sl",&ar);
        int at=location(ar,file);
        if (!at) continue;
        if (frames.size()>1) frames+=",";
        frames+="{\"level\":"+std::to_string(i)+",\"name\":"+quote(ar.source+11)+",\"file\":"+quote(file)+",\"line\":"+std::to_string(at)+",\"locals\":[";
        bool first=true;
        auto variable=[&](const std::string& name) {
            if (!first) frames+=",";
            frames+="{\"key\":"+quote(name)+",\"info\":"+variableInfo(L)+"}";
            first=false;
        };
        for (int j=1;j<80;++j) {
            auto key=lua_getlocal(L,&ar,j);
            if (!key) break;
            if (key[0]!='(' && !lua_isfunction(L,-1) && !lua_isnil(L,-1)) variable(key);
            lua_pop(L,1);
        }
        lua_getinfo(L,"f",&ar);
        lua_getfenv(L,-1);
        lua_pushliteral(L,"this");
        lua_rawget(L,-2);
        if (lua_istable(L,-1)) variable("this");
        lua_pop(L,3);
        frames+="]}";
    }
    pausedState=L;
    luaPaused=true;
    post("debug.lua",frames+"]");
    while (luaPaused && panel && panel->hwnd) {
        MSG m{};
        int result=GetMessageW(&m,nullptr,0,0);
        if (result<=0) {
            if (!result) PostQuitMessage(int(m.wParam));
            resume();
            break;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    pausedState=nullptr;
}

// Arm the compiler before it executes the first Lua statement. The scope
// covers only this render; the inspector's own VM must never inherit it.
ZionJSSources::Reload::Reload(ZionJSSources& source,Preview& next):owner(source) {
    if (!owner.view || tracing || (owner.stops.empty() && owner.jsStops.empty())) return;
    owner.nextTarget=&next;
    owner.step.clear();
    tracing=&owner;
    load.context=&owner;
    load.line=owner.stops.empty()?nullptr:line;
    load.prepare=[](void* ptr,ZionJSWebView view,void* h,lua_State* L,const char* html) {
        auto& session=*static_cast<ZionJSSources*>(ptr);
        try {return session.prepare(view,h,L,html);}
        catch (...) {session.awaiting=0;return false;}
    };
}
ZionJSSources::Reload::~Reload() {
    if (!load.context) return;
    tracing=nullptr;
    owner.nextTarget=nullptr;
    owner.step.clear();
    owner.post("debug.rendered","{}");
}

// WKE accepts requests asynchronously. Wait for their acknowledgements before
// handing HTML to the loader, without running the host's general message loop.
void ZionJSSources::beforeCommand(const std::string& json) {
    awaiting=1;
    if (!send(view,json.c_str())) throw std::runtime_error("Cannot queue breakpoint");
    MSG msg{};
    auto deadline=GetTickCount64()+1500;
    while (awaiting==1 && GetTickCount64()<deadline) {
        if (!PeekMessageW(&msg,nullptr,WM_APP+1,WM_APP+1,PM_REMOVE)) break;
        if (msg.message==WM_QUIT) { PostQuitMessage(static_cast<int>(msg.wParam)); break; }
        DispatchMessageW(&msg);
    }
    if (awaiting!=0) throw std::runtime_error("Debugger command not acknowledged");
}

bool ZionJSSources::prepare(wkeWebView* w,void* h,lua_State* L,const std::string& html) {
    RemoveWindowSubclass(target->hwnd,guard,UINT_PTR(this));
    detach(view);
    view=nullptr;
    nextTarget->hwnd=static_cast<HWND>(h);
    attach(*nextTarget,w,L);
    beforeCommand(R"({"id":-1,"method":"Debugger.enable"})");
    // Count actual generated lines, including CSS, in the replacement document.
    std::istringstream input(html);
    std::string text,file;
    int line=0,origin=0;
    bool script=false;
    std::string segments="[";
    while (std::getline(input,text)) {
        size_t start=text.rfind("<script>");
        if (start!=std::string::npos) { script=true;file.clear();start+=8; }
        else start=0;
        if (script) {
            const auto from=text.find_first_not_of(" ;\t",start);
            if (from!=std::string::npos && text.compare(from,8,"/*@zion:")==0) {
                auto colon=text.find(':',from+8), end=text.find("*/",from+8);
                if (colon!=std::string::npos && end!=std::string::npos && colon<end) {
                    file=text.substr(colon+1,end-colon-1);
                    origin=std::atoi(text.c_str()+from+8);
                    if (segments.size()>1) segments+=",";
                    segments+="{\"file\":"+quote(file)+",\"line\":"+std::to_string(origin)+",\"start\":"+std::to_string(line)+"}";
                }
            }
            if (!file.empty() && jsStops.count({file,origin}))
                beforeCommand("{\"id\":-1,\"method\":\"Debugger.setBreakpointByUrl\",\"params\":{\"url\":\"file:///dummy\",\"lineNumber\":"+std::to_string(line)+"}}");
            ++origin;
            if (text.find("</script>",start)!=std::string::npos) script=false;
        }
        ++line;
    }
    post("debug.segments",segments+"]");
    return true;
}

void ZionJSSources::replay() {
    replayRequested=false;
    if (!view || tracing || paused()) return;
    auto L=zionjsGetLuaState(target->window);
    if (!L) return;
    auto old=lua_gethook(L);
    int mask=lua_gethookmask(L), count=lua_gethookcount(L);
    step=stops.empty()?"stepInto":"";
    tracing=this;
    lua_getfield(L,LUA_REGISTRYINDEX,"zion.replay");
    lua_sethook(L,line,LUA_MASKLINE|LUA_MASKCOUNT,2000000);
    int error=lua_pcall(L,0,0,0);
    tracing=nullptr;
    lua_sethook(L,old,mask,count);
    std::string result="null";
    if (error) { result=quote(lua_tostring(L,-1)); lua_pop(L,1); }
    post("debug.end",result);
}
