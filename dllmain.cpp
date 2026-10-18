// dllmain.cpp : Defines the entry point for the DLL application.

#define _USE_MATH_DEFINES

#include <cmath>
#include <string>
#include <sstream>
#include <fstream>
#include <limits>

#include <Windows.h>

#include "MinHook.h"
#include "utf8_to_utf16.h"
#include "Vanilla1121_functions.h"
#include "inSight.h"
#include "distanceBetween.h"
#include "modernNameplateDistance.h"
#include "targeting.h"
#include "notifyOS.h"
#include "timer.h"
#include "gameQuit.h"
#include "coffTimeDateStamp.h"
#include "screenshot.h"
#include "gameSocket.h"
#include "editCamera.h"
#include "performanceProfiling.h"
#include "LuaDebug.h"
#include "FPScap.h"
#include "edit_CWorld_Intersect.h"
#include "weather.h"
#include "polyfill.h"
#include "sceneBegin_sceneEnd.h"
#include "gameEvent.h"

using namespace std;

HMODULE moduleSelf = 0;

LUA_CFUNCTION p_original_UnitXP = NULL;
auto p_UnitXP = reinterpret_cast<LUA_CFUNCTION>(0x517350);

typedef void(__fastcall* FUNCTION_ADDRESS_CHECK_0x42a320)(uint32_t);
static auto p_function_address_check_0x42a320 = reinterpret_cast<FUNCTION_ADDRESS_CHECK_0x42a320>(0x42a320);
static FUNCTION_ADDRESS_CHECK_0x42a320 p_original_function_address_check_0x42a320 = NULL;
void __fastcall disabled_function_address_check_0x42a320(uint32_t addr) {
    return;
}

int __fastcall detoured_UnitXP(void* L) {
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
        else if (cmd == "facing" && lua_gettop(L) >= 2) {
            // UnitXP("facing", unit) -> rawFacing, effectiveFacing (radians, 0 = north, counter-clockwise)
            // unit: unit token or GUID string. nil when the unit is not visible.
            float rawFacing = 0, effectiveFacing = 0;
            if (lua_isstring(L, 2) && UnitXP_facing(string{ lua_tostring(L, 2) }, rawFacing, effectiveFacing)) {
                lua_pushnumber(L, rawFacing);
                lua_pushnumber(L, effectiveFacing);
                return 2;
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



BOOL APIENTRY DllMain(HMODULE hModule,
    DWORD  ul_reason_for_call,
    LPVOID lpReserved
)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
    {
        // We should not disable Thread Library Calls even we are not using it.
        // Because static version of C run-time library needs it: https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain
        //DisableThreadLibraryCalls(hModule);

        if (MH_Initialize() != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to initialize MinHook library.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }

        // Store module handle
        moduleSelf = hModule;

        // Initialize performance profiling
        perfReset();

        polyfill_checkCPU();
        if (SSE2 == false) {
            MessageBoxW(NULL, utf8_to_utf16(u8"UnitXP Service Pack 3 requires a CPU supporting SSE2 instructions. The loading procedure is quiting.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }

        editCamera_init();

        scene_init();

        initFPScap();

        // We do the same as DXVK/VanillaFixes
        SetProcessDPIAware();

        if (edit_CWorld_Intersect_init() == false) {
            return FALSE;
        }

        if (MH_CreateHook(p_function_address_check_0x42a320, &disabled_function_address_check_0x42a320, reinterpret_cast<LPVOID*>(&p_original_function_address_check_0x42a320)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to disabled function address check.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_UnitXP, &detoured_UnitXP, reinterpret_cast<LPVOID*>(&p_original_UnitXP)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for UnitXP function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_addNameplate, &detoured_addNameplate, reinterpret_cast<LPVOID*>(&p_original_addNameplate)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for addNameplate function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_renderWorld, &detoured_renderWorld, reinterpret_cast<LPVOID*>(&p_original_renderWorld)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for renderWorld function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_gameQuit_0x41f9b0, &detoured_gameQuit_0x41f9b0, reinterpret_cast<LPVOID*>(&p_original_gameQuit_0x41f9b0)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for gameQuit function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_CTgaFile_Write_0x5a4810, &detoured_CTgaFile_Write_0x5a4810, reinterpret_cast<LPVOID*>(&p_original_CTgaFile_Write_0x5a4810)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for screenShot function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHookApiEx(L"WSOCK32.DLL", "connect", &detoured_connect, reinterpret_cast<LPVOID*>(&p_original_connect), reinterpret_cast<LPVOID*>(&p_connect)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for gameSocket send function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_CGCamera_updateCallback_0x511bc0, &detoured_CGCamera_updateCallback_0x511bc0, reinterpret_cast<LPVOID*>(&p_original_CGCamera_updateCallback_0x511bc0)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for camera updateCallback function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_OrganicSmooth, &detoured_OrganicSmooth, reinterpret_cast<LPVOID*>(&p_original_OrganicSmooth)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for OrganicSmooth function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_weather_setType, &detoured_weather_setType, reinterpret_cast<LPVOID*>(&p_original_weather_setType)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for weather_setType function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_1, &detoured_operator_multiply_1, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_1)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_1 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_2, &detoured_operator_multiply_2, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_2)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_2 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_3, &detoured_operator_multiply_3, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_3)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_3 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_4, &detoured_operator_multiply_4, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_4)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_4 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_6, &detoured_operator_multiply_6, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_6)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_6 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_operator_multiply_assign_1, &detoured_operator_multiply_assign_1, reinterpret_cast<LPVOID*>(&p_original_operator_multiply_assign_1)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for operator_multiply_assign_1 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_matrix_translate_1, &detoured_matrix_translate_1, reinterpret_cast<LPVOID*>(&p_original_matrix_translate_1)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for matrix_translate_1 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_matrix_scale_1, &detoured_matrix_scale_1, reinterpret_cast<LPVOID*>(&p_original_matrix_scale_1)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for matrix_scale_1 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_matrix_scale_2, &detoured_matrix_scale_2, reinterpret_cast<LPVOID*>(&p_original_matrix_scale_2)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for matrix_scale_2 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_fun_0x7be490, &detoured_fun_0x7be490, reinterpret_cast<LPVOID*>(&p_original_fun_0x7be490)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for fun_0x7be490 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_fun_0x7bdfc0, &detoured_fun_0x7bdfc0, reinterpret_cast<LPVOID*>(&p_original_fun_0x7bdfc0)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for fun_0x7bdfc0 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_matrix_rotate_1, &detoured_matrix_rotate_1, reinterpret_cast<LPVOID*>(&p_original_matrix_rotate_1)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for matrix_rotate_1 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_transformAABox, &detoured_transformAABox, reinterpret_cast<LPVOID*>(&p_original_transformAABox)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for transformAABox function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_lua_sqrt, &detoured_lua_sqrt, reinterpret_cast<LPVOID*>(&p_original_lua_sqrt)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for lua_sqrt function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (ERMS) {
            if (MH_CreateHook(p_blit_hub, &detoured_blit_hub, reinterpret_cast<LPVOID*>(&p_original_blit_hub)) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for blit_hub function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
        }
        if (MH_CreateHook(p_squaredMagnitude, &detoured_squaredMagnitude, reinterpret_cast<LPVOID*>(&p_original_squaredMagnitude)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for squaredMagnitude function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_calculatePlaneNormal, &detoured_calculatePlaneNormal, reinterpret_cast<LPVOID*>(&p_original_calculatePlaneNormal)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for calculatePlaneNormal function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_crossProduct, &detoured_crossProduct, reinterpret_cast<LPVOID*>(&p_original_crossProduct)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for crossProduct function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_dotProduct, &detoured_dotProduct, reinterpret_cast<LPVOID*>(&p_original_dotProduct)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for dotProduct function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_evaluatePolynomial, &detoured_evaluatePolynomial, reinterpret_cast<LPVOID*>(&p_original_evaluatePolynomial)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for evaluatePolynomial function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHookApiEx(L"KERNEL32.DLL", "EnterCriticalSection", &detoured_enterCriticalSection, reinterpret_cast<LPVOID*>(&p_original_enterCriticalSection), reinterpret_cast<LPVOID*>(&p_enterCriticalSection)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for EnterCriticalSection function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_sceneEnd, &detoured_sceneEnd, reinterpret_cast<LPVOID*>(&p_original_sceneEnd)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for sceneEnd function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_createWorldText, &detoured_createWorldText, reinterpret_cast<LPVOID*>(&p_original_createWorldText)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for createWorldText function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_sceneBegin, &detoured_sceneBegin, reinterpret_cast<LPVOID*>(&p_original_sceneBegin)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for sceneBegin function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_fun_0x7c29f0, &detoured_fun_0x7c29f0, reinterpret_cast<LPVOID*>(&p_original_fun_0x7c29f0)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for fun_0x7c29f0 function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_releaseD3dResources, &detoured_releaseD3dResources, reinterpret_cast<LPVOID*>(&p_original_releaseD3dResources)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for releaseD3dResources function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_CreateHook(p_gxDevice_scenePresent, &detoured_gxDevice_scenePresent, reinterpret_cast<LPVOID*>(&p_original_gxDevice_scenePresent)) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed to create hook for gxDevice_scenePresent function.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
            MessageBoxW(NULL, utf8_to_utf16(u8"Failed when enabling hooks.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
            return FALSE;
        }
        break;
    }
    case DLL_PROCESS_DETACH:
    {
        // According to https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain
        // We should only free resources when lpReserved == NULL
        // Otherwise we should wait for OS to reclaim the memory
        if (lpReserved == NULL) {
            if (MH_DisableHook(MH_ALL_HOOKS) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to disable hooks. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_gxDevice_scenePresent) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for gxDevice_scenePresent function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_releaseD3dResources) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for releaseD3dResources function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_fun_0x7c29f0) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for fun_0x7c29f0 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_sceneBegin) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for sceneBegin function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_createWorldText) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for createWorldText function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_sceneEnd) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for sceneEnd function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_enterCriticalSection) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for EnterCriticalSection function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_evaluatePolynomial) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for dotProduct function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_dotProduct) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for dotProduct function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_crossProduct) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for crossProduct function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_calculatePlaneNormal) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for calculatePlaneNormal function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_squaredMagnitude) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for squaredMagnitude function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (ERMS) {
                if (MH_RemoveHook(p_blit_hub) != MH_OK) {
                    MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for blit_hub function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                    return FALSE;
                }
            }
            if (MH_RemoveHook(p_lua_sqrt) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for lua_sqrt function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_transformAABox) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for transformAABox function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_matrix_rotate_1) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for matrix_rotate_1 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_fun_0x7bdfc0) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for fun_0x7bdfc0 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_fun_0x7be490) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for fun_0x7be490 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_matrix_scale_2) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for matrix_scale_2 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_matrix_scale_1) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for matrix_scale_1 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_matrix_translate_1) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for matrix_translate_1 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_assign_1) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_assign_1 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_6) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_6 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_4) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_4 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_3) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_3 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_2) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_2 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_operator_multiply_1) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for operator_multiply_1 function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_weather_setType) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for weather_setType function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_OrganicSmooth) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for OrganicSmooth function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_CGCamera_updateCallback_0x511bc0) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for camera updateCallback function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_connect) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for gameSocket connect function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_CTgaFile_Write_0x5a4810) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for screenShot function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_gameQuit_0x41f9b0) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for gameQuit function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_renderWorld) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for renderWorld function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_addNameplate) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for addNameplate function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_UnitXP) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for UnitXP function. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (MH_RemoveHook(p_function_address_check_0x42a320) != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to remove hook for function address check. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
            if (edit_CWorld_Intersect_end() == false) {
                return FALSE;
            }
            if (MH_Uninitialize() != MH_OK) {
                MessageBoxW(NULL, utf8_to_utf16(u8"Failed when to uninitialize MinHook. Game might crash later.").data(), utf8_to_utf16(u8"UnitXP Service Pack 3").data(), MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
                return FALSE;
            }
        }
        break;
    }
    }
    return TRUE;
}
