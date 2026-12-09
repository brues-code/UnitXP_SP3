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
#include "LuaDebug.h"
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

static int __fastcall detoured_UnitXP(void* L) {
    if (lua_gettop(L) >= 2) {
        string cmd{ lua_tostring(L, 1) };

        auto sw = switches.find(cmd);
        if (sw != switches.end()) {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable" || subcmd == "disable") {
                settings_set(sw->second.setting, subcmd == "enable" ? "1" : "0");
            }
            lua_pushboolean(L, *sw->second.value);
            return 1;
        }

        auto camera = cameraSettings.find(cmd);
        if (camera != cameraSettings.end()) {
            if (string{ lua_tostring(L, 2) } == "set" && lua_isnumber(L, 3)) {
                const double value = lua_tonumber(L, 3);
                settings_set(camera->second.setting, numberText(value < camera->second.min ? camera->second.min : value > camera->second.max ? camera->second.max : value));
            }
            lua_pushnumber(L, *camera->second.value);
            return 1;
        }


        if (cmd == "addCombatText" && lua_gettop(L) >= 6) {
            std::string type{ lua_tostring(L,2) };
            std::string text{ lua_tostring(L,3) };

            const uint8_t r = colorByte(L, 4);
            const uint8_t g = colorByte(L, 5);
            const uint8_t b = colorByte(L, 6);

            if (type == "crit") {
                scene_addCritText(text, r, g, b, 255);
            }
            else if (type == "downward") {
                scene_addSmallFloatingText(text, r, g, b, 255, worldText::down);
            }
            else if (type == "arc") {
                scene_addSmallFloatingText(text, r, g, b, 255, worldText::arc);
            }
            else {
                scene_addSmallFloatingText(text, r, g, b, 255, worldText::up);
            }
            lua_pushboolean(L, scene_isEnabled);
            return 1;
        }
        else if (cmd == "inSight" && lua_gettop(L) >= 3) {
            int result = UnitXP_inSight(lua_tostring(L, 2), lua_tostring(L, 3));
            if (result >= 0) {
                lua_pushboolean(L, result);
                return 1;
            }
            else {
                lua_pushnil(L);
                return 1;
            }
        }
        else if (cmd == "distanceBetween" && lua_gettop(L) >= 3) {
            distanceMeters meter = METER_RANGED; // While in-DLL we default to METER_GAUSSIAN, for Lua we default to METER_RANGED
            if (lua_gettop(L) >= 4) {
                string meterName{ lua_tostring(L, 4) };
                if (meterName == "meleeAutoAttack") {
                    meter = METER_MELEE_AUTOATTACK;
                }
                else if (meterName == "AoE") {
                    meter = METER_AOE;
                }
                else if (meterName == "chains") {
                    meter = METER_CHAINS;
                }
                else if (meterName == "Gaussian") {
                    meter = METER_GAUSSIAN;
                }
            }

            float result = UnitXP_distanceBetween(lua_tostring(L, 2), lua_tostring(L, 3), meter);
            if (result >= 0) {
                lua_pushnumber(L, result);
                return 1;
            }
            else {
                lua_pushnil(L);
                return 1;
            }
        }
        else if (cmd == "behind" && lua_gettop(L) >= 3) {
            int result = UnitXP_behind(lua_tostring(L, 2), lua_tostring(L, 3));
            if (result >= 0) {
                lua_pushboolean(L, result);
                return 1;
            }
            else {
                lua_pushnil(L);
                return 1;
            }
        }
        else if (cmd == "target") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "nearestEnemy") {
                lua_pushboolean(L, targetNearestEnemy(FLT_MAX));
                return 1;
            }
            if (subcmd == "nextEnemyConsideringDistance") {
                lua_pushboolean(L, targetEnemyConsideringDistance(&selectNext));
                return 1;
            }
            if (subcmd == "previousEnemyConsideringDistance") {
                lua_pushboolean(L, targetEnemyConsideringDistance(&selectPrevious));
                return 1;
            }
            if (subcmd == "nextEnemyInCycle") {
                lua_pushboolean(L, targetEnemyInCycle(&selectNext));
                return 1;
            }
            if (subcmd == "previousEnemyInCycle") {
                lua_pushboolean(L, targetEnemyInCycle(&selectPrevious));
                return 1;
            }
            if (subcmd == "nextMarkedEnemyInCycle") {
                if (lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                    lua_pushboolean(L, targetMarkedEnemyInCycle(&selectNextMark, lua_tostring(L, 3)));
                }
                else {
                    lua_pushboolean(L, targetMarkedEnemyInCycle(&selectNextMark, ""));
                }
                return 1;
            }
            if (subcmd == "previousMarkedEnemyInCycle") {
                if (lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                    lua_pushboolean(L, targetMarkedEnemyInCycle(&selectPreviousMark, lua_tostring(L, 3)));
                }
                else {
                    lua_pushboolean(L, targetMarkedEnemyInCycle(&selectPreviousMark, ""));
                }
                return 1;
            }
            // A range in yards may follow; the far range otherwise
            if (subcmd == "farthestInCombat") {
                float distanceLimit = targetingFarRange;
                if (lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                    double n = lua_tonumber(L, 3);
                    if (n > 0.0 && n < FLT_MAX) {
                        distanceLimit = static_cast<float>(n);
                    }
                }
                lua_pushboolean(L, targetFarthestInCombatEnemy(distanceLimit));
                return 1;
            }
            if (subcmd == "mostHP") {
                lua_pushboolean(L, targetEnemyWithMostHP(targetingFarRange));
                return 1;
            }
            if (subcmd == "worldBoss") {
                lua_pushboolean(L, targetWorldBoss(FLT_MAX));
                return 1;
            }
            if (subcmd == "rangeCone") {
                if (lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                    settings_set("UXP_TargetRangeCone", numberText(lua_tonumber(L, 3)));
                }
                lua_pushnumber(L, targetingRangeCone);
                return 1;
            }
            if (subcmd == "farRange") {
                if (lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                    settings_set("UXP_TargetFarRange", numberText(lua_tonumber(L, 3)));
                }
                lua_pushnumber(L, targetingFarRange);
                return 1;
            }
            if (subcmd == "disableInCombatFilter") {
                settings_set("UXP_TargetInCombatFilter", "0");
                lua_pushboolean(L, targetingInCombatFilter);
                return 1;
            }
            if (subcmd == "enableInCombatFilter") {
                settings_set("UXP_TargetInCombatFilter", "1");
                lua_pushboolean(L, targetingInCombatFilter);
                return 1;
            }
            lua_pushnil(L);
            return 1;
        }
        else if (cmd == "timer") {
            string subcmd{ lua_tostring(L,2) };
            if (subcmd == "arm" && lua_gettop(L) >= 5 && lua_isnumber(L, 3) && lua_isnumber(L, 4) && lua_isstring(L, 5)) {
                lua_pushnumber(L, timer_arm(static_cast<uint32_t>(lua_tonumber(L, 3)), lua_tostring(L, 5), static_cast<uint32_t>(lua_tonumber(L, 4))));
                return 1;
            }
            if (subcmd == "disarm" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                lua_pushboolean(L, timer_disarm(static_cast<uint32_t>(lua_tonumber(L, 3))));
                return 1;
            }
            if (subcmd == "size") {
                lua_pushnumber(L, static_cast<double>(timer_count()));
                return 1;
            }
            lua_pushnil(L);
            return 1;
        }
        else if (cmd == "notify") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "taskbarIcon") {
                flashTaskbarIcon();
                lua_pushboolean(L, true);
                return 1;
            }

            if (subcmd == "systemSound" && lua_gettop(L) >= 3) {
                string soundName{ lua_tostring(L, 3) };
                lua_pushboolean(L, playSystemSound(soundName));
                return 1;
            }

            lua_pushnil(L);
            return 1;
        }
        else if (cmd == "debug") {
            string subcmd{ lua_tostring(L,2) };
            if (subcmd == "breakpoint") {
                int result = LuaDebug_breakpoint();
                lua_pushnumber(L, result);
                return 1;
            }
        }
        else if (cmd == "FPScap") {
            if (lua_isnumber(L, 2)) {
                settings_set("UXP_FPSCap", numberText(lua_tonumber(L, 2)));
            }
            lua_pushnumber(L, fpsCapForeground);
            return 1;
        }
        else if (cmd == "backgroundFPScap") {
            if (lua_isnumber(L, 2)) {
                settings_set("UXP_BackgroundFPSCap", numberText(lua_tonumber(L, 2)));
            }
            lua_pushnumber(L, fpsCapBackground);
            return 1;
        }
        else if (cmd == "nop") {
            lua_pushboolean(L, true);
            return 1;
        }
        else if (cmd == "version") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "coffTimeDateStamp") {
                lua_pushnumber(L, coffTimeDateStamp());
                return 1;
            }
            // The release tag this DLL was built from (CMakeLists.txt), or "dev"
            if (subcmd == "tag") {
                lua_pushstring(L, UNITXP_VERSION_TAG);
                return 1;
            }
        }
        else if (cmd == "weatherAlwaysClear") {
            // "enable" and "disable" switch always-clear weather on and off for every type; the others let one type
            // through or turn it away. Each returns whether rain, snow and sandstorm are let through.
            string subcmd{ lua_tostring(L, 2) };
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
        }
        else if (cmd == "combatTextSP3") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                settings_set("UXP_CombatText", "1");
                lua_pushboolean(L, scene_useXP3combatText);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "disable") {
                settings_set("UXP_CombatText", "0");
                lua_pushboolean(L, scene_useXP3combatText);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setFontSize" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_CombatTextFontSize", numberText(lua_tonumber(L, 3)));
                lua_pushnumber(L, scene_fontSize);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setNameplateHeight" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_CombatTextHeight", numberText(lua_tonumber(L, 3)));
                lua_pushnumber(L, worldText::nameplateHeight);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setFontName" && lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                settings_set("UXP_CombatTextFont", lua_tostring(L, 3));
                lua_pushstring(L, scene_userSelectedFontName);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // Crits pop like the stock client's ("wow") or fade in and shake ("classic")
            if (subcmd == "setCritStyle" && lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                settings_set("UXP_WowStyleCrit", lua_tostring(L, 3) == "wow" ? "1" : "0");
                lua_pushstring(L, worldText::wowStyleCrit ? "wow" : "classic");
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // How big a wow-style crit grows, in percent of the big font's size, 100 to 500
            if (subcmd == "setCritPeakScale" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_CritPeakScale", numberText(lua_tonumber(L, 3)));
                lua_pushnumber(L, worldText::critPeakScale * 100.0);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // The size a wow-style crit settles at, in percent of the big font's size, 50 to 300
            if (subcmd == "setCritEndScale" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_CritEndScale", numberText(lua_tonumber(L, 3)));
                lua_pushnumber(L, worldText::critEndScale * 100.0);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // How long a wow-style crit takes to grow, in milliseconds, 10 to 1000
            if (subcmd == "setCritPopUpTime" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_CritPopUpTime", numberText(lua_tonumber(L, 3)));
                lua_pushnumber(L, worldText::critPopUpTime * 1000.0);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "debugText") {
                lua_pushstring(L, scene_debugText());
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            lua_pushnil(L);
            return 1;
        }
        else if (cmd == "behindThreshold") {
            string subcmd{ lua_tostring(L,2) };
            if (subcmd == "set" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                settings_set("UXP_BehindThreshold", numberText(lua_tonumber(L, 3)));
            }
            lua_pushnumber(L, behind_threshold);
            return 1;
        }
        else if (cmd == "performanceProfile") {
            lua_pushstring(L, perfSummary().data());

            string subcmd{ lua_tostring(L,2) };
            if (subcmd == "reset") {
                perfReset();
            }

            return 1;
        }
        else if (cmd == "gameLocale") {
            lua_pushnumber(L, vanilla1121_gameLocale());
            return 1;
        } 
        else if (cmd == "screenshot") {
            settings_set("UXP_PerfectScreenshot", lua_tostring(L, 2) == "perfect" ? "1" : "0");
            lua_pushnumber(L, screenshot_filetype);
            return 1;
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
