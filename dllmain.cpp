// dllmain.cpp : Defines the entry point for the DLL application.

#define _USE_MATH_DEFINES

#include <cmath>
#include <string>
#include <sstream>
#include <fstream>
#include <limits>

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
#include "gameEvent.h"

using namespace std;

HMODULE moduleSelf = 0;

// Script::UnitXP 0x517350, the client's Lua UnitXP(), which UnitXP_SP3 extends with its commands
static LUA_CFUNCTION p_original_UnitXP = NULL;

// CheckFunctionPointer 0x42a320: void __fastcall (uint32_t address)
typedef void(__fastcall* CHECKFUNCTIONPOINTER)(uint32_t);
static CHECKFUNCTIONPOINTER p_original_function_address_check_0x42a320 = NULL;
static void __fastcall disabled_function_address_check_0x42a320(uint32_t addr) {
    return;
}

static int __fastcall detoured_UnitXP(void* L) {
    if (lua_gettop(L) >= 2) {
        string cmd{ lua_tostring(L, 1) };

        if (cmd == "addCombatText" && lua_gettop(L) >= 6) {
            std::string type{ lua_tostring(L,2) };
            std::string text{ lua_tostring(L,3) };

            // Lua color ranges from 0.0 to 1.0
            double n = lua_tonumber(L, 4) * 255.0;
            uint8_t r = n >= 0.0 && n < 256.0 ? static_cast<uint8_t>(n) : 255;
            n = lua_tonumber(L, 5) * 255.0;
            uint8_t g = n >= 0.0 && n < 256.0 ? static_cast<uint8_t>(n) : 255;
            n = lua_tonumber(L, 6) * 255.0;
            uint8_t b = n >= 0.0 && n < 256.0 ? static_cast<uint8_t>(n) : 255;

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
        else if (cmd == "onEvent") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "PLAYER_ENTERING_WORLD") {
                onPlayerEnteringWorld();
                lua_pushboolean(L, true);
                return 1;
            }
            if (subcmd == "PLAYER_LEAVING_WORLD") {
                onPlayerLeavingWorld();
                lua_pushboolean(L, true);
                return 1;
            }
            if (subcmd == "PLAYER_REGEN_ENABLED") {
                onPlayerRegenEnabled();
                lua_pushboolean(L, true);
                return 1;
            }
            if (subcmd == "PLAYER_REGEN_DISABLED") {
                onPlayerRegenDisabled();
                lua_pushboolean(L, true);
                return 1;
            }
            lua_pushnil(L);
            return 1;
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
                lua_pushnumber(L, gTimer.add(static_cast<uint64_t>(lua_tonumber(L, 3)), lua_tostring(L, 5), static_cast<uint64_t>(lua_tonumber(L, 4))));
                return 1;
            }
            if (subcmd == "disarm" && lua_gettop(L) >= 3 && lua_isnumber(L, 3)) {
                lua_pushboolean(L, gTimer.remove(static_cast<CppTime::timer_id>(lua_tonumber(L, 3))));
                return 1;
            }
            if (subcmd == "size") {
                lua_pushnumber(L, gTimer.size());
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
        else if (cmd == "modernNameplateDistance") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                modernNameplateDistance = true;
            }
            else if (subcmd == "disable") {
                modernNameplateDistance = false;
            }
            lua_pushboolean(L, modernNameplateDistance);
            return 1;
        }
        else if (cmd == "hideCritterNameplate") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                hideCritterNameplate = true;
            }
            else if (subcmd == "disable") {
                hideCritterNameplate = false;
            }
            lua_pushboolean(L, hideCritterNameplate);
            return 1;
        }
        else if (cmd == "prioritizeTargetNameplate") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                prioritizeTargetNameplate = true;
            }
            else if (subcmd == "disable") {
                prioritizeTargetNameplate = false;
            }
            lua_pushboolean(L, prioritizeTargetNameplate);
            return 1;
        }
        else if (cmd == "prioritizeMarkedNameplate") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                prioritizeMarkedNameplate = true;
            }
            else if (subcmd == "disable") {
                prioritizeMarkedNameplate = false;
            }
            lua_pushboolean(L, prioritizeMarkedNameplate);
            return 1;
        }
        else if (cmd == "nameplateCombatFilter") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                nameplateCombatFilter = true;
            }
            else if (subcmd == "disable") {
                nameplateCombatFilter = false;
            }
            lua_pushboolean(L, nameplateCombatFilter);
            return 1;
        }
        else if (cmd == "showInCombatNameplatesNearPlayer") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                showInCombatNameplatesNearPlayer = true;
            }
            else if (subcmd == "disable") {
                showInCombatNameplatesNearPlayer = false;
            }
            lua_pushboolean(L, showInCombatNameplatesNearPlayer);
            return 1;
        }
        else if (cmd == "FPScap") {
            if (lua_isnumber(L, 2)) {
                double v = lua_tonumber(L, 2);
                if (v < 1) {
                    targetFrameInterval.QuadPart = 0;
                }
                else if (v > 500) {
                    targetFrameInterval.QuadPart = getPerformanceCounterFrequency().QuadPart / 500;
                }
                else {
                    targetFrameInterval.QuadPart = getPerformanceCounterFrequency().QuadPart / static_cast<LONGLONG>(v);
                }
            }
            if (targetFrameInterval.QuadPart > 0) {
                lua_pushnumber(L, static_cast<double>(getPerformanceCounterFrequency().QuadPart / targetFrameInterval.QuadPart));
            }
            else {
                lua_pushnumber(L, 0);
            }
            return 1;
        }
        else if (cmd == "backgroundFPScap") {
            if (lua_isnumber(L, 2)) {
                double v = lua_tonumber(L, 2);
                if (v < 1) {
                    backgroundFrameInterval.QuadPart = 0;
                }
                else if (v > 500) {
                    backgroundFrameInterval.QuadPart = getPerformanceCounterFrequency().QuadPart / 500;
                }
                else {
                    backgroundFrameInterval.QuadPart = getPerformanceCounterFrequency().QuadPart / static_cast<LONGLONG>(v);
                }
            }
            if (backgroundFrameInterval.QuadPart > 0) {
                lua_pushnumber(L, static_cast<double>(getPerformanceCounterFrequency().QuadPart / backgroundFrameInterval.QuadPart));
            }
            else {
                lua_pushnumber(L, 0);
            }
            return 1;
        }
        else if (cmd == "cameraHeight") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "set" && lua_isnumber(L, 3)) {
                float userValue = static_cast<float>(lua_tonumber(L, 3));
                if (userValue < 0.0f) {
                    userValue = 0.0f;
                }
                if (userValue > 4.0f) {
                    userValue = 4.0f;
                }
                cameraVerticalAddend = userValue;
            }
            lua_pushnumber(L, cameraVerticalAddend);
            return 1;
        }
        else if (cmd == "cameraVerticalDisplacement") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "set" && lua_isnumber(L, 3)) {
                float userValue = static_cast<float>(lua_tonumber(L, 3));
                if (userValue < -1.0f) {
                    userValue = -1.0f;
                }
                if (userValue > 4.0f) {
                    userValue = 4.0f;
                }
                cameraVerticalAddend = userValue;
            }
            lua_pushnumber(L, cameraVerticalAddend);
            return 1;
        }
        else if (cmd == "cameraHorizontalDisplacement") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "set" && lua_isnumber(L, 3)) {
                float userValue = static_cast<float>(lua_tonumber(L, 3));
                if (userValue < -4.0f) {
                    userValue = -4.0f;
                }
                if (userValue > 4.0f) {
                    userValue = 4.0f;
                }
                cameraHorizontalAddend = userValue;
            }
            lua_pushnumber(L, cameraHorizontalAddend);
            return 1;
        }
        else if (cmd == "cameraPitch") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "set" && lua_isnumber(L, 3)) {
                float userValue = static_cast<float>(lua_tonumber(L, 3));
                if (userValue < 0.0f) {
                    userValue = 0.0f;
                }
                if (userValue > 0.3f) {
                    userValue = 0.3f;
                }
                cameraPitchAddend = userValue;
            }
            lua_pushnumber(L, cameraPitchAddend);
            return 1;
        }
        else if (cmd == "cameraFollowTarget") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                cameraFollowTarget = true;
            }
            if (subcmd == "disable") {
                cameraFollowTarget = false;
            }
            lua_pushboolean(L, cameraFollowTarget);
            return 1;
        }
        else if (cmd == "cameraOrganicSmooth") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                cameraOrganicSmooth = true;
            }
            if (subcmd == "disable") {
                cameraOrganicSmooth = false;
            }
            lua_pushboolean(L, cameraOrganicSmooth);
            return 1;
        }
        else if (cmd == "cameraPinHeight") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                cameraPinHeight = true;
            }
            if (subcmd == "disable") {
                cameraPinHeight = false;
            }
            lua_pushboolean(L, cameraPinHeight);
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
            if (subcmd == "additionalInformation") {
                lua_pushstring(L, "Konaka-main");
                return 1;
            }
        }
        else if (cmd == "weatherAlwaysClear") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                weather_noRain = true;
                weather_noSnow = true;
                weather_noSandstorm = true;
                lua_pushboolean(L, true);
                return 1;
            }
            else if (subcmd == "disable") {
                weather_noRain = false;
                weather_noSnow = false;
                weather_noSandstorm = false;
                lua_pushboolean(L, false);
                return 1;
            }
            else if (subcmd == "enableRain") {
                weather_noRain = false;
                lua_pushboolean(L, true);
                return 1;
            }
            else if (subcmd == "disableRain") {
                weather_noRain = true;
                lua_pushboolean(L, false);
                return 1;
            }
            else if (subcmd == "enableSnow") {
                weather_noSnow = false;
                lua_pushboolean(L, true);
                return 1;
            }
            else if (subcmd == "disableSnow") {
                weather_noSnow = true;
                lua_pushboolean(L, false);
                return 1;
            }
            else if (subcmd == "enableSandstorm") {
                weather_noSandstorm = false;
                lua_pushboolean(L, true);
                return 1;
            }
            else if (subcmd == "disableSandstorm") {
                weather_noSandstorm = true;
                lua_pushboolean(L, false);
                return 1;
            }
            else {
                lua_pushboolean(L, !weather_noRain);
                lua_pushboolean(L, !weather_noSnow);
                lua_pushboolean(L, !weather_noSandstorm);
                return 3;
            }
        }
        else if (cmd == "hideEXPtext") {
            string subcmd{ lua_tostring(L, 2) };
            if (subcmd == "enable") {
                scene_hideEXPtext = true;
            }
            if (subcmd == "disable") {
                scene_hideEXPtext = false;
            }
            lua_pushboolean(L, scene_hideEXPtext);
            return 1;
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
    { "CheckFunctionPointer", 0x42a320, &disabled_function_address_check_0x42a320, &p_original_function_address_check_0x42a320 },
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

        moduleSelf = hModule;

        perfReset();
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
