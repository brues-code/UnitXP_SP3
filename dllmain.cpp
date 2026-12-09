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

using namespace std;


// Script::UnitXP 0x517350, the client's Lua UnitXP(), which UnitXP_SP3 extends with its commands
static LUA_CFUNCTION p_original_UnitXP = NULL;

// The commands that switch a setting: "enable" turns it on and "disable" off; each answers the setting
static const unordered_map<string, bool*> switches = {
    { "modernNameplateDistance", &modernNameplateDistance },
    { "hideCritterNameplate", &hideCritterNameplate },
    { "prioritizeTargetNameplate", &prioritizeTargetNameplate },
    { "prioritizeMarkedNameplate", &prioritizeMarkedNameplate },
    { "nameplateCombatFilter", &nameplateCombatFilter },
    { "showInCombatNameplatesNearPlayer", &showInCombatNameplatesNearPlayer },
    { "cameraFollowTarget", &cameraFollowTarget },
    { "cameraOrganicSmooth", &cameraOrganicSmooth },
    { "cameraPinHeight", &cameraPinHeight },
    { "hideEXPtext", &scene_hideEXPtext },
};

// The camera commands: "set" with a number stores it, clamped to the range; each answers the setting
struct CameraSetting {
    float* value;
    float min;
    float max;
};
static const unordered_map<string, CameraSetting> cameraSettings = {
    { "cameraHeight", { &cameraVerticalAddend, 0.0f, 4.0f } },
    { "cameraVerticalDisplacement", { &cameraVerticalAddend, -1.0f, 4.0f } },
    { "cameraHorizontalDisplacement", { &cameraHorizontalAddend, -4.0f, 4.0f } },
    { "cameraPitch", { &cameraPitchAddend, 0.0f, 0.3f } },
};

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
            if (subcmd == "enable") {
                *sw->second = true;
            }
            else if (subcmd == "disable") {
                *sw->second = false;
            }
            lua_pushboolean(L, *sw->second);
            return 1;
        }

        auto camera = cameraSettings.find(cmd);
        if (camera != cameraSettings.end()) {
            if (string{ lua_tostring(L, 2) } == "set" && lua_isnumber(L, 3)) {
                float value = static_cast<float>(lua_tonumber(L, 3));
                *camera->second.value = value < camera->second.min ? camera->second.min : value > camera->second.max ? camera->second.max : value;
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
                    double n = lua_tonumber(L, 3);
                    if (n > 1.99 && n < FLT_MAX) {
                        targetingRangeCone = static_cast<float>(n);
                    }
                }
                lua_pushnumber(L, targetingRangeCone);
                return 1;
            }
            if (subcmd == "farRange") {
                if (lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                    double n = lua_tonumber(L, 3);
                    if (n > 25.0 && n < 61.0) {
                        targetingFarRange = static_cast<float>(n);
                    }
                }
                lua_pushnumber(L, targetingFarRange);
                return 1;
            }
            if (subcmd == "disableInCombatFilter") {
                targetingInCombatFilter = false;
                lua_pushboolean(L, targetingInCombatFilter);
                return 1;
            }
            if (subcmd == "enableInCombatFilter") {
                targetingInCombatFilter = true;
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
                double v = lua_tonumber(L, 2);
                fpsCapForeground = v < 1 ? 0 : v > 500 ? 500 : static_cast<int>(v);
            }
            lua_pushnumber(L, fpsCapForeground);
            return 1;
        }
        else if (cmd == "backgroundFPScap") {
            if (lua_isnumber(L, 2)) {
                double v = lua_tonumber(L, 2);
                fpsCapBackground = v < 1 ? 0 : v > 500 ? 500 : static_cast<int>(v);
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
                weather_noRain = weather_noSnow = weather_noSandstorm = subcmd == "enable";
            }
            else if (subcmd == "enableRain" || subcmd == "disableRain") {
                weather_noRain = subcmd == "disableRain";
            }
            else if (subcmd == "enableSnow" || subcmd == "disableSnow") {
                weather_noSnow = subcmd == "disableSnow";
            }
            else if (subcmd == "enableSandstorm" || subcmd == "disableSandstorm") {
                weather_noSandstorm = subcmd == "disableSandstorm";
            }
            weather_refresh();
            lua_pushboolean(L, !weather_noRain);
            lua_pushboolean(L, !weather_noSnow);
            lua_pushboolean(L, !weather_noSandstorm);
            return 3;
        }
        else if (cmd == "combatTextSP3") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                scene_useXP3combatText = true;
                lua_pushboolean(L, scene_useXP3combatText);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "disable") {
                scene_useXP3combatText = false;
                lua_pushboolean(L, scene_useXP3combatText);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setFontSize" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                double fontSize = lua_tonumber(L, 3);
                if (fontSize < 10.0) {
                    fontSize = 10.0;
                }
                if (fontSize > 100.0) {
                    fontSize = 100.0;
                }
                scene_fontSize = static_cast<int>(fontSize);
                scene_needReloadFont = true;

                lua_pushnumber(L, scene_fontSize);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setNameplateHeight" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                double height = lua_tonumber(L, 3);
                if (height <= 0.0) {
                    height = 0.0;
                }
                if (height >= 256.0) {
                    height = 256.0;
                }
                worldText::nameplateHeight = height;
                lua_pushnumber(L, worldText::nameplateHeight);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            if (subcmd == "setFontName" && lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                std::string userFontName = lua_tostring(L, 3);
                scene_userSelectedFontName = userFontName;
                scene_needReloadFont = true;

                lua_pushstring(L, scene_userSelectedFontName);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // Crits pop like the stock client's ("wow") or fade in and shake ("classic")
            if (subcmd == "setCritStyle" && lua_gettop(L) >= 3 && lua_isstring(L, 3)) {
                const bool wow = lua_tostring(L, 3) == "wow";
                if (wow != worldText::wowStyleCrit) {
                    worldText::wowStyleCrit = wow;
                    scene_needReloadFont = true;
                }
                lua_pushstring(L, worldText::wowStyleCrit ? "wow" : "classic");
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // How big a wow-style crit grows, in percent of the big font's size, 100 to 500
            if (subcmd == "setCritPeakScale" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                const double percent = std::fmax(100.0, std::fmin(500.0, lua_tonumber(L, 3)));
                worldText::critPeakScale = percent / 100.0;
                lua_pushnumber(L, percent);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // The size a wow-style crit settles at, in percent of the big font's size, 50 to 300
            if (subcmd == "setCritEndScale" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                const double percent = std::fmax(50.0, std::fmin(300.0, lua_tonumber(L, 3)));
                if (std::fabs(worldText::critEndScale - percent / 100.0) > 0.0001) {
                    worldText::critEndScale = percent / 100.0;
                    scene_needReloadFont = true;
                }
                lua_pushnumber(L, percent);
                lua_pushboolean(L, scene_isEnabled);
                return 2;
            }
            // How long a wow-style crit takes to grow, in milliseconds, 10 to 1000
            if (subcmd == "setCritPopUpTime" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                const double ms = std::fmax(10.0, std::fmin(1000.0, lua_tonumber(L, 3)));
                worldText::critPopUpTime = ms / 1000.0;
                lua_pushnumber(L, ms);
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
                double n = lua_tonumber(L, 3);
                if (n < 0) {
                    n = 0;
                }
                if (n > M_PI) {
                    n = M_PI;
                }
                behind_threshold = static_cast<float>(n);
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
            string subcmd{ lua_tostring(L,2) };
            if (subcmd == "perfect") {
                screenshot_filetype = SCREENSHOT_FILETYPE::png;
            }
            else {
                screenshot_filetype = SCREENSHOT_FILETYPE::jpg;
            }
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
