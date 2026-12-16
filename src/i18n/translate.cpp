#include "base/log.h"
#include "translate.h"
#include "lang_service.h"
#include "base/json.h"
#include "runtime.h"
#include "zionjs.h"

std::string ZTranslate::languageEvent(const std::string& language) {
    ZJsonOwned event;
    event.setString("language",language);
    return event.toString();
}
// Internal calls use the same public operations as C consumers, never onWebCall.
bool ZTranslate::dispatch(const std::string& method,const std::string& args,std::string& result) {
    if (method=="zionjs.language") {
        result=languageEvent(ZionJSRuntime::instance().languages().currentLanguage());
        return true;
    }
    if (method!="zionjs.translateTable" && method!="zionjs.translateString") return false;
    ZIONJS_DEBUG("Translation request method=%s",method.c_str());
    auto request=ZJsonOwned::parse(args);
    const char* lang=request.stringValue("lang");
    if (method=="zionjs.translateTable") {
        const char* table=zionjsGetTranslateTable(lang);
        result=table?table:"null";
    } else {
        auto text=zionjsGetTranslateString(request.stringValue("key"),request.stringValue("fallback"),lang);
        result=text?ZJsonOwned(cJSON_CreateString(text)).toString():"null";
    }
    return true;
}
