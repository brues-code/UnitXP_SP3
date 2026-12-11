// dllmain.cpp : Defines the entry point for the DLL application.

#define _USE_MATH_DEFINES

#include <cmath>
#include <string>
#include <sstream>
#include <fstream>
#include <limits>
#include <unordered_map>

#include <Windows.h>

#include "MinHook.h"
#include "hooks.h"
#include "utf8_to_utf16.h"
#include "Vanilla1121_functions.h"
#include "inSight.h"
#include "distanceBetween.h"
#include "modernNameplateDistance.h"
#include "targeting.h"
#include "notifyOS.h"
#include "timer.h"
#include "coffTimeDateStamp.h"
#include "screenshot.h"
#include "gameSocket.h"
#include "editCamera.h"
#include "performanceProfiling.h"
#include "FPScap.h"
#include "weather.h"
#include "sceneBegin_sceneEnd.h"
#include "settings.h"

using namespace std;


// Script::UnitXP 0x517350, the client's Lua UnitXP(), which UnitXP_SP3 extends with its commands
static LUA_CFUNCTION p_original_UnitXP = NULL;

// The commands below change a setting through its CVar (settings.h), which saves it, and answer the setting

// The commands that switch a setting: "enable" turns it on and "disable" off
struct Switch {
    const char* setting;
    const bool* value;
};
static const unordered_map<string, Switch> switches = {
    { "modernNameplateDistance", { "UXP_ModernNameplateDistance", &modernNameplateDistance } },
    { "hideCritterNameplate", { "UXP_HideCritterNameplate", &hideCritterNameplate } },
    { "prioritizeTargetNameplate", { "UXP_PrioritizeTargetNameplate", &prioritizeTargetNameplate } },
    { "prioritizeMarkedNameplate", { "UXP_PrioritizeMarkedNameplate", &prioritizeMarkedNameplate } },
    { "nameplateCombatFilter", { "UXP_NameplateCombatFilter", &nameplateCombatFilter } },
    { "showInCombatNameplatesNearPlayer", { "UXP_ShowInCombatNameplatesNearPlayer", &showInCombatNameplatesNearPlayer } },
    { "cameraFollowTarget", { "UXP_CameraFollowTarget", &cameraFollowTarget } },
    { "cameraOrganicSmooth", { "UXP_CameraOrganicSmooth", &cameraOrganicSmooth } },
    { "cameraPinHeight", { "UXP_CameraPinHeight", &cameraPinHeight } },
    { "hideEXPtext", { "UXP_HideEXPText", &scene_hideEXPtext } },
};

// The camera commands: "set" with a number stores it, clamped to the range
struct CameraSetting {
    const char* setting;
    const float* value;
    double min;
    double max;
};
static const unordered_map<string, CameraSetting> cameraSettings = {
    { "cameraHeight", { "UXP_CameraVerticalDisplacement", &cameraVerticalAddend, 0.0, 4.0 } },
    { "cameraVerticalDisplacement", { "UXP_CameraVerticalDisplacement", &cameraVerticalAddend, -1.0, 4.0 } },
    { "cameraHorizontalDisplacement", { "UXP_CameraHorizontalDisplacement", &cameraHorizontalAddend, -4.0, 4.0 } },
    { "cameraPitch", { "UXP_CameraPitch", &cameraPitchAddend, 0.0, 0.3 } },
};

// A number as a setting's text
static string numberText(double n) {
    char text[32] = {};
    snprintf(text, sizeof text, "%g", n);
    return text;
}

// A Lua colour component, 0.0 to 1.0, as a byte; 255 out of range
static uint8_t colorByte(void* L, int index) {
    const double n = lua_tonumber(L, index) * 255.0;
    return n >= 0.0 && n < 256.0 ? static_cast<uint8_t>(n) : 255;
}

static bool hasNumber(void* L, int index) {
    return lua_gettop(L) >= index && lua_isnumber(L, index);
}

static bool hasString(void* L, int index) {
    return lua_gettop(L) >= index && lua_isstring(L, index);
}

// Sets a setting to the number at index; false when the call has no number there
static bool setFromNumber(void* L, int index, const char* setting) {
    if (hasNumber(L, index) == false) {
        return false;
    }
    settings_set(setting, numberText(lua_tonumber(L, index)));
    return true;
}

static int pushBoolean(void* L, bool value) {
    lua_pushboolean(L, value);
    return 1;
}

static int pushNumber(void* L, double value) {
    lua_pushnumber(L, value);
    return 1;
}

static int pushString(void* L, const string& value) {
    lua_pushstring(L, value);
    return 1;
}

static int pushNil(void* L) {
    lua_pushnil(L);
    return 1;
}

// A test's answer: true for 1, false for 0, nil for -1, an error
static int pushTest(void* L, int result) {
    return result < 0 ? pushNil(L) : pushBoolean(L, result != 0);
}

// A command answers with the number of values it pushed, or -1 when it does not take the call
typedef int (*Command)(void* L);
typedef unordered_map<string, Command> Commands;

// Runs the command a table has for the string at index; -1 when it has none
static int dispatch(const Commands& commands, void* L, int index) {
    auto command = commands.find(lua_tostring(L, index));
    return command != commands.end() ? command->second(L) : -1;
}

// The meter named at index, or fallback when the call names none it knows
static distanceMeters meterAt(void* L, int index, distanceMeters fallback) {
    static const unordered_map<string, distanceMeters> meters = {
        { "ranged", METER_RANGED },
        { "meleeAutoAttack", METER_MELEE_AUTOATTACK },
        { "AoE", METER_AOE },
        { "chains", METER_CHAINS },
        { "Gaussian", METER_GAUSSIAN },
    };
    auto meter = meters.find(lua_gettop(L) >= index ? lua_tostring(L, index) : "");
    return meter != meters.end() ? meter->second : fallback;
}

// The range in yards at index, or fallback when the call gives no positive one
static float rangeAt(void* L, int index, float fallback) {
    const double range = hasNumber(L, index) ? lua_tonumber(L, index) : 0.0;
    return range > 0.0 && range < FLT_MAX ? static_cast<float>(range) : fallback;
}

// UnitXP("target", ...): whether it found a target, for the ones that look for one
static const Commands targetCommands = {
    // A range in yards may follow; no limit otherwise
    { "nearestEnemy", [](void* L) { return pushBoolean(L, targetNearestEnemy(rangeAt(L, 3, FLT_MAX))); } },
    { "nextEnemyConsideringDistance", [](void* L) { return pushBoolean(L, targetEnemyConsideringDistance(&selectNext)); } },
    { "previousEnemyConsideringDistance", [](void* L) { return pushBoolean(L, targetEnemyConsideringDistance(&selectPrevious)); } },
    { "nextEnemyInCycle", [](void* L) { return pushBoolean(L, targetEnemyInCycle(&selectNext)); } },
    { "previousEnemyInCycle", [](void* L) { return pushBoolean(L, targetEnemyInCycle(&selectPrevious)); } },
    // The marks to cycle through may follow, such as "8712"; every mark otherwise
    { "nextMarkedEnemyInCycle", [](void* L) { return pushBoolean(L, targetMarkedEnemyInCycle(&selectNextMark, hasString(L, 3) ? lua_tostring(L, 3) : "")); } },
    { "previousMarkedEnemyInCycle", [](void* L) { return pushBoolean(L, targetMarkedEnemyInCycle(&selectPreviousMark, hasString(L, 3) ? lua_tostring(L, 3) : "")); } },
    // A range in yards may follow; the far range otherwise
    { "farthestInCombat", [](void* L) { return pushBoolean(L, targetFarthestInCombatEnemy(rangeAt(L, 3, targetingFarRange))); } },
    { "mostHP", [](void* L) { return pushBoolean(L, targetEnemyWithMostHP(targetingFarRange)); } },
    { "worldBoss", [](void* L) { return pushBoolean(L, targetWorldBoss(FLT_MAX)); } },
    { "rangeCone", [](void* L) {
        setFromNumber(L, 3, "UXP_TargetRangeCone");
        return pushNumber(L, targetingRangeCone);
    } },
    { "farRange", [](void* L) {
        setFromNumber(L, 3, "UXP_TargetFarRange");
        return pushNumber(L, targetingFarRange);
    } },
    { "disableInCombatFilter", [](void* L) {
        settings_set("UXP_TargetInCombatFilter", "0");
        return pushBoolean(L, targetingInCombatFilter);
    } },
    { "enableInCombatFilter", [](void* L) {
        settings_set("UXP_TargetInCombatFilter", "1");
        return pushBoolean(L, targetingInCombatFilter);
    } },
};

// UnitXP("combatTextSP3", ...): each answers its setting, and the command adds whether the combat text can draw
static const Commands combatTextCommands = {
    { "enable", [](void* L) {
        settings_set("UXP_CombatText", "1");
        return pushBoolean(L, scene_useXP3combatText);
    } },
    { "disable", [](void* L) {
        settings_set("UXP_CombatText", "0");
        return pushBoolean(L, scene_useXP3combatText);
    } },
    { "setFontSize", [](void* L) { return setFromNumber(L, 3, "UXP_CombatTextFontSize") ? pushNumber(L, scene_fontSize) : -1; } },
    { "setNameplateHeight", [](void* L) { return setFromNumber(L, 3, "UXP_CombatTextHeight") ? pushNumber(L, worldText::nameplateHeight) : -1; } },
    { "setFontName", [](void* L) {
        if (hasString(L, 3) == false) {
            return -1;
        }
        settings_set("UXP_CombatTextFont", lua_tostring(L, 3));
        return pushString(L, scene_userSelectedFontName);
    } },
    // Crits pop like the stock client's ("wow") or fade in and shake ("classic")
    { "setCritStyle", [](void* L) {
        if (hasString(L, 3) == false) {
            return -1;
        }
        settings_set("UXP_WowStyleCrit", lua_tostring(L, 3) == "wow" ? "1" : "0");
        return pushString(L, worldText::wowStyleCrit ? "wow" : "classic");
    } },
    // How big a wow-style crit grows, in percent of the big font's size, 100 to 500
    { "setCritPeakScale", [](void* L) { return setFromNumber(L, 3, "UXP_CritPeakScale") ? pushNumber(L, worldText::critPeakScale * 100.0) : -1; } },
    // The size a wow-style crit settles at, in percent of the big font's size, 50 to 300
    { "setCritEndScale", [](void* L) { return setFromNumber(L, 3, "UXP_CritEndScale") ? pushNumber(L, worldText::critEndScale * 100.0) : -1; } },
    // How long a wow-style crit takes to grow, in milliseconds, 10 to 1000
    { "setCritPopUpTime", [](void* L) { return setFromNumber(L, 3, "UXP_CritPopUpTime") ? pushNumber(L, worldText::critPopUpTime * 1000.0) : -1; } },
    { "debugText", [](void* L) { return pushString(L, scene_debugText()); } },
};

// The commands other than the switches and the camera settings
static const Commands commands = {
    // UnitXP("addCombatText", kind, text, r, g, b): a crit, or a small text that floats "downward", in an "arc" or up
    { "addCombatText", [](void* L) {
        if (lua_gettop(L) < 6) {
            return -1;
        }
        const string kind = lua_tostring(L, 2);
        const string text = lua_tostring(L, 3);
        const uint8_t r = colorByte(L, 4);
        const uint8_t g = colorByte(L, 5);
        const uint8_t b = colorByte(L, 6);
        if (kind == "crit") {
            scene_addCritText(text, r, g, b, 255);
        }
        else {
            scene_addSmallFloatingText(text, r, g, b, 255, kind == "downward" ? worldText::down : kind == "arc" ? worldText::arc : worldText::up);
        }
        return pushBoolean(L, scene_isEnabled);
    } },
    { "inSight", [](void* L) { return lua_gettop(L) < 3 ? -1 : pushTest(L, UnitXP_inSight(lua_tostring(L, 2), lua_tostring(L, 3))); } },
    // Measured as ranged spells measure unless a meter follows; nil when a unit is missing
    { "distanceBetween", [](void* L) {
        if (lua_gettop(L) < 3) {
            return -1;
        }
        const float distance = UnitXP_distanceBetween(lua_tostring(L, 2), lua_tostring(L, 3), meterAt(L, 4, METER_RANGED));
        return distance >= 0 ? pushNumber(L, distance) : pushNil(L);
    } },
    // UnitXP("enemiesAround", unit, yards [, meter]): measured as area spells measure unless a meter follows; nil when
    // the unit is missing
    { "enemiesAround", [](void* L) {
        if (hasNumber(L, 3) == false) {
            return -1;
        }
        const int count = countEnemiesAround(vanilla1121_unitObject(vanilla1121_unitGUID(lua_tostring(L, 2))),
            static_cast<float>(lua_tonumber(L, 3)), meterAt(L, 4, METER_AOE));
        return count >= 0 ? pushNumber(L, count) : pushNil(L);
    } },
    { "behind", [](void* L) { return lua_gettop(L) < 3 ? -1 : pushTest(L, UnitXP_behind(lua_tostring(L, 2), lua_tostring(L, 3))); } },
    { "behindThreshold", [](void* L) {
        if (lua_tostring(L, 2) == "set") {
            setFromNumber(L, 3, "UXP_BehindThreshold");
        }
        return pushNumber(L, behind_threshold);
    } },
    { "target", [](void* L) {
        const int results = dispatch(targetCommands, L, 2);
        return results >= 0 ? results : pushNil(L);
    } },
    { "timer", [](void* L) {
        const string subcmd = lua_tostring(L, 2);
        if (subcmd == "arm" && hasNumber(L, 3) && hasNumber(L, 4) && hasString(L, 5)) {
            return pushNumber(L, timer_arm(static_cast<uint32_t>(lua_tonumber(L, 3)), lua_tostring(L, 5), static_cast<uint32_t>(lua_tonumber(L, 4))));
        }
        if (subcmd == "disarm" && hasNumber(L, 3)) {
            return pushBoolean(L, timer_disarm(static_cast<uint32_t>(lua_tonumber(L, 3))));
        }
        if (subcmd == "size") {
            return pushNumber(L, static_cast<double>(timer_count()));
        }
        return pushNil(L);
    } },
    { "notify", [](void* L) {
        const string subcmd = lua_tostring(L, 2);
        if (subcmd == "taskbarIcon") {
            flashTaskbarIcon();
            return pushBoolean(L, true);
        }
        if (subcmd == "systemSound" && lua_gettop(L) >= 3) {
            return pushBoolean(L, playSystemSound(lua_tostring(L, 3)));
        }
        return pushNil(L);
    } },
    { "FPScap", [](void* L) {
        setFromNumber(L, 2, "UXP_FPSCap");
        return pushNumber(L, fpsCapForeground);
    } },
    { "backgroundFPScap", [](void* L) {
        setFromNumber(L, 2, "UXP_BackgroundFPSCap");
        return pushNumber(L, fpsCapBackground);
    } },
    { "nop", [](void* L) { return pushBoolean(L, true); } },
    { "version", [](void* L) {
        const string subcmd = lua_tostring(L, 2);
        if (subcmd == "coffTimeDateStamp") {
            return pushNumber(L, coffTimeDateStamp());
        }
        // The release tag this DLL was built from (CMakeLists.txt), or "dev"
        if (subcmd == "tag") {
            return pushString(L, UNITXP_VERSION_TAG);
        }
        return -1;
    } },
    // "enable" and "disable" switch always-clear weather on and off for every type; the others let one type through or
    // turn it away. Each answers whether rain, snow and sandstorm are let through.
    { "weatherAlwaysClear", [](void* L) {
        const string subcmd = lua_tostring(L, 2);
        if (subcmd == "enable" || subcmd == "disable") {
            const char* clear = subcmd == "enable" ? "1" : "0";
            settings_set("UXP_WeatherNoRain", clear);
            settings_set("UXP_WeatherNoSnow", clear);
            settings_set("UXP_WeatherNoSandstorm", clear);
        }
        else if (subcmd == "enableRain" || subcmd == "disableRain") {
            settings_set("UXP_WeatherNoRain", subcmd == "disableRain" ? "1" : "0");
        }
        else if (subcmd == "enableSnow" || subcmd == "disableSnow") {
            settings_set("UXP_WeatherNoSnow", subcmd == "disableSnow" ? "1" : "0");
        }
        else if (subcmd == "enableSandstorm" || subcmd == "disableSandstorm") {
            settings_set("UXP_WeatherNoSandstorm", subcmd == "disableSandstorm" ? "1" : "0");
        }
        lua_pushboolean(L, !weather_noRain);
        lua_pushboolean(L, !weather_noSnow);
        lua_pushboolean(L, !weather_noSandstorm);
        return 3;
    } },
    { "combatTextSP3", [](void* L) {
        const int results = dispatch(combatTextCommands, L, 2);
        if (results < 0) {
            return pushNil(L);
        }
        lua_pushboolean(L, scene_isEnabled);
        return results + 1;
    } },
    // The profile's text, before "reset" clears it
    { "performanceProfile", [](void* L) {
        pushString(L, perfSummary());
        if (lua_tostring(L, 2) == "reset") {
            perfReset();
        }
        return 1;
    } },
    { "gameLocale", [](void* L) { return pushNumber(L, vanilla1121_gameLocale()); } },
    { "screenshot", [](void* L) {
        settings_set("UXP_PerfectScreenshot", lua_tostring(L, 2) == "perfect" ? "1" : "0");
        return pushNumber(L, screenshot_filetype);
    } },
};

static int __fastcall detoured_UnitXP(void* L) {
    if (lua_gettop(L) >= 2) {
        const string cmd = lua_tostring(L, 1);

        auto sw = switches.find(cmd);
        if (sw != switches.end()) {
            const string subcmd = lua_tostring(L, 2);
            if (subcmd == "enable" || subcmd == "disable") {
                settings_set(sw->second.setting, subcmd == "enable" ? "1" : "0");
            }
            return pushBoolean(L, *sw->second.value);
        }

        auto camera = cameraSettings.find(cmd);
        if (camera != cameraSettings.end()) {
            if (lua_tostring(L, 2) == "set" && hasNumber(L, 3)) {
                const double value = lua_tonumber(L, 3);
                settings_set(camera->second.setting, numberText(value < camera->second.min ? camera->second.min : value > camera->second.max ? camera->second.max : value));
            }
            return pushNumber(L, *camera->second.value);
        }

        const int results = dispatch(commands, L, 1);
        if (results >= 0) {
            return results;
        }
    }
    return p_original_UnitXP(L);
}

static const HookRegistration hooks[] = {
    { "Script::UnitXP", 0x517350, &detoured_UnitXP, &p_original_UnitXP },
};

// Hooks stay in place when the process exits: removing them freezes every thread, and code that still
// runs during exit may call a hooked function. An unload by FreeLibrary (lpReserved == NULL) removes
// them, because their code goes away with the DLL.
BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    switch (ul_reason_for_call) {
    case DLL_PROCESS_ATTACH:
        // We should not disable Thread Library Calls even we are not using it.
        // Because static version of C run-time library needs it: https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain

        if (MH_Initialize() != MH_OK) {
            MessageBoxW(NULL, L"Failed to initialize MinHook library.", L"UnitXP Service Pack 3", MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }

        editCamera_init();
        scene_init();
        initFPScap();

        // We do the same as DXVK/VanillaFixes
        SetProcessDPIAware();

        if (installHooks() == false) {
            MH_Uninitialize();
            return FALSE;
        }
        break;
    case DLL_PROCESS_DETACH:
        if (lpReserved == NULL) {
            MH_Uninitialize();
        }
        break;
    }
    return TRUE;
}
