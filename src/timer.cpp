// Lua timers on the client's own event timers, which its loop runs on the main thread in each tick's
// timer phase, before the frame.

#include <unordered_map>

#include "timer.h"
#include "Vanilla1121_functions.h"

// EventSetTimer 0x4200a0: uint32_t __fastcall (uint32_t delay, void* handler, void* argument), a one-shot
// timer on the current context. The loop calls handler(&{delay in seconds, now}, argument) once when due.
typedef int(__fastcall* TIMERHANDLER)(const void* data, void* argument);
typedef uint32_t(__fastcall* EVENTSETTIMER)(uint32_t delay, TIMERHANDLER handler, void* argument);
static const auto p_eventSetTimer = reinterpret_cast<EVENTSETTIMER>(0x4200a0);

// EventKillTimer 0x4203e0: void __fastcall (uint32_t id, uint32_t unused, uint32_t unused)
typedef void(__fastcall* EVENTKILLTIMER)(uint32_t id, uint32_t unused1, uint32_t unused2);
static const auto p_eventKillTimer = reinterpret_cast<EVENTKILLTIMER>(0x4203e0);

struct LuaTimer {
    std::string handler;
    uint32_t period = 0;
    // The script context of the code that armed it, which the handler runs under
    uint32_t scriptContext = 0;
    // The client timer that fires it next
    uint32_t clientTimer = 0;
};

static std::unordered_map<uint32_t, LuaTimer> timers{};
static uint32_t nextId = 1;

static int __fastcall onTimer(const void* data, void* argument) {
    const uint32_t id = reinterpret_cast<uint32_t>(argument);
    auto it = timers.find(id);
    if (it == timers.end()) {
        return 1;
    }

    // Re-armed or forgotten before the handler runs, which may disarm or arm timers
    const LuaTimer timer = it->second;
    if (timer.period > 0) {
        it->second.clientTimer = p_eventSetTimer(timer.period, &onTimer, argument);
    }
    else {
        timers.erase(it);
    }

    void* L = GetContext();
    uint32_t previousContext = 0;
    vanilla1121_luaBegin(previousContext, timer.scriptContext);
    // Under the client's error handler, as FrameScriptCallFunction 0x704cf0 calls a script, so an error in the
    // handler shows as any script's does; a name that is not a function does nothing
    lua_pusherrorhandler(L);
    lua_getglobal(L, timer.handler);
    if (lua_type(L, -1) == LUA_TFUNCTION) {
        lua_pushnumber(L, id);
        if (lua_pcall(L, 1, 0, -3) != 0) {
            lua_pop(L, 1);
        }
    }
    else {
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    vanilla1121_luaEnd(previousContext);
    return 1;
}

uint32_t timer_arm(uint32_t delay, const std::string& handler, uint32_t period) {
    if (handler.empty()) {
        return 0;
    }

    const uint32_t id = nextId++;
    LuaTimer& timer = timers[id];
    timer.handler = handler;
    timer.period = period;
    timer.scriptContext = vanilla1121_luaExecutionState();
    timer.clientTimer = p_eventSetTimer(delay, &onTimer, reinterpret_cast<void*>(id));
    return id;
}

bool timer_disarm(uint32_t id) {
    auto it = timers.find(id);
    if (it == timers.end()) {
        return false;
    }
    p_eventKillTimer(it->second.clientTimer, 0, 0);
    timers.erase(it);
    return true;
}

size_t timer_count() {
    return timers.size();
}
