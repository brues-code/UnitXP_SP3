#include <cstdint>

#include "hooks.h"
#include "timer.h"
#include "LuaDebug.h"
#include "sceneBegin_sceneEnd.h"
#include "utf8_to_utf16.h"
#include "FPScap.h"

// EventPostClose 0x41f9b0: void __fastcall (uint32_t handle), which stops the client's main loop
typedef void(__fastcall* EVENTPOSTCLOSE)(uint32_t handle);
static EVENTPOSTCLOSE p_original_eventPostClose = NULL;

// Releases what UnitXP holds before the client shuts down.
static void __fastcall detoured_eventPostClose(uint32_t handle) {
    scene_end();

    gTimer.end();

    LuaDebug_end();

    utf8_clearRenderRanges();

    endFPScap();

    p_original_eventPostClose(handle);
}

static const HookRegistration hooks[] = {
    { "EventPostClose", 0x41f9b0, &detoured_eventPostClose, &p_original_eventPostClose },
};
