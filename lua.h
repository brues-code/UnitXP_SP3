#pragma once

// The client's Lua 5.0 API, at its addresses in the 1.12.1 client. Every function is __fastcall with the
// state first. benilla-re names each one.

#include <cstdint>
#include <string>

typedef int(__fastcall* LUA_CFUNCTION)(void* L);

// basic types
#define LUA_TNONE (-1)
#define LUA_TNIL (0)
#define LUA_TBOOLEAN (1)
#define LUA_TLIGHTUSERDATA (2)
#define LUA_TNUMBER (3)
#define LUA_TSTRING (4)
#define LUA_TTABLE (5)
#define LUA_TFUNCTION (6)
#define LUA_TUSERDATA (7)
#define LUA_TTHREAD (8)
// pseudo-indices
#define LUA_REGISTRYINDEX (-10000)
#define LUA_GLOBALSINDEX (-10001)

namespace luaDetail {
    template<typename R, typename... Args>
    R call(uintptr_t address, Args... args) {
        return reinterpret_cast<R(__fastcall*)(Args...)>(address)(args...);
    }
}

// FrameScript::GetContext 0x7040d0, the interface's Lua state
inline void* GetContext() {
    return reinterpret_cast<void* (__cdecl*)()>(0x7040d0)();
}

inline int lua_gettop(void* L) { return luaDetail::call<int>(0x6f3070, L); }
inline void lua_settop(void* L, int index) { luaDetail::call<void>(0x6f3080, L, index); }
#define lua_pop(L,n) lua_settop(L, -(n)-1)
inline void lua_remove(void* L, int index) { luaDetail::call<void>(0x6f30d0, L, index); }
inline void lua_pushvalue(void* L, int index) { luaDetail::call<void>(0x6f3350, L, index); }
inline int lua_type(void* L, int index) { return luaDetail::call<int>(0x6f3400, L, index); }
inline int lua_isnumber(void* L, int index) { return luaDetail::call<int>(0x6f34d0, L, index); }
inline int lua_isstring(void* L, int index) { return luaDetail::call<int>(0x6f3510, L, index); }
inline double lua_tonumber(void* L, int index) { return luaDetail::call<double>(0x6f3620, L, index); }
inline int lua_toboolean(void* L, int index) { return luaDetail::call<int>(0x6f3660, L, index); }
inline void lua_pushnil(void* L) { luaDetail::call<void>(0x6f37f0, L); }
inline void lua_pushnumber(void* L, double n) { luaDetail::call<void>(0x6f3810, L, n); }
inline void lua_pushboolean(void* L, int b) { luaDetail::call<void>(0x6f39f0, L, b); }
inline void lua_gettable(void* L, int index) { luaDetail::call<void>(0x6f3a40, L, index); }
inline int lua_pcall(void* L, int nArgs, int nResults, int errFunction) { return luaDetail::call<int>(0x6f41a0, L, nArgs, nResults, errFunction); }
inline int lua_next(void* L, int index) { return luaDetail::call<int>(0x6f4450, L, index); }
inline const void* lua_topointer(void* L, int index) { return luaDetail::call<const void*>(0x6f3790, L, index); }
inline void lua_getfenv(void* L, int index) { luaDetail::call<void>(0x6f3d50, L, index); }
// Pushes the nth upvalue of the function at funcIndex and returns its name, or null without pushing
inline const char* lua_getupvalue(void* L, int funcIndex, int n) { return luaDetail::call<const char*>(0x6f4660, L, funcIndex, n); }

inline void lua_pushstring(void* L, const std::string& s) { luaDetail::call<void>(0x6f3890, L, s.c_str()); }
#define lua_getglobal(L, name) (lua_pushstring(L, name), lua_gettable(L, LUA_GLOBALSINDEX))

// A copy, since Lua may collect the string once its value leaves the stack; empty for a value that is not
// a string or a number
inline std::string lua_tostring(void* L, int index) {
    const char* s = luaDetail::call<const char*>(0x6f3690, L, index);
    return s != NULL ? s : "";
}

// The name of a type tag; empty for none
inline std::string lua_typename(void* L, int type) {
    const char* s = luaDetail::call<const char*>(0x6f3480, L, type);
    return s != NULL ? s : "";
}

// The debug interface
#define LUA_IDSIZE (60)

struct lua_Debug {
    int event;
    const char* name;     /* (n) */
    const char* namewhat; /* (n) `global', `local', `field', `method' */
    const char* what;     /* (S) `Lua', `C', `main', `tail' */
    const char* source;   /* (S) */
    int currentline;      /* (l) */
    int nups;             /* (u) number of upvalues */
    int linedefined;      /* (S) */
    char short_src[LUA_IDSIZE]; /* (S) */
    /* private part */
    int i_ci;  /* active function */
};

// event codes
#define LUA_HOOKCALL (0)
#define LUA_HOOKRET (1)
#define LUA_HOOKLINE (2)
#define LUA_HOOKCOUNT (3)
#define LUA_HOOKTAILRET (4)
// event masks
#define LUA_MASKCALL (1 << LUA_HOOKCALL)
#define LUA_MASKRET (1 << LUA_HOOKRET)
#define LUA_MASKLINE (1 << LUA_HOOKLINE)
#define LUA_MASKCOUNT (1 << LUA_HOOKCOUNT)

typedef void(__fastcall* lua_Hook)(void* L, lua_Debug* ar);

inline int lua_getstack(void* L, int level, lua_Debug* ar) { return luaDetail::call<int>(0x6fbaa0, L, level, ar); }
inline int lua_getinfo(void* L, const char* what, lua_Debug* ar) { return luaDetail::call<int>(0x6fbc70, L, what, ar); }
// Pushes the nth local of a call level and returns its name, or null without pushing
inline const char* lua_getlocal(void* L, const lua_Debug* ar, int n) { return luaDetail::call<const char*>(0x6fbb20, L, ar, n); }
inline int lua_sethook(void* L, lua_Hook func, int mask, int count) { return luaDetail::call<int>(0x6fba40, L, func, mask, count); }
inline lua_Hook lua_gethook(void* L) { return luaDetail::call<lua_Hook>(0x6fba70, L); }
