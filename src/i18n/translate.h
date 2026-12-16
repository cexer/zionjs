#pragma once
#include <string>

namespace ZTranslate {
std::string languageEvent(const std::string& language);
bool dispatch(const std::string& method,const std::string& args,std::string& result);
}
