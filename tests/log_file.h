#pragma once
#include "zionjs.h"
void __cdecl onConsole(ZionJSWindow* window, int level, const char* source, int line,
                        const char* message, void* opaque);
int startLogging(int smoke);
