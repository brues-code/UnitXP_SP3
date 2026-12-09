#pragma once

#include "lua.h"

int LuaDebug_breakpoint();
void __fastcall LuaDebug_hook(void* L, lua_Debug* ar);

// L is default to GetContext(), it would be set inside LuaDebug_end()
void LuaDebug_end(void* L = NULL);
