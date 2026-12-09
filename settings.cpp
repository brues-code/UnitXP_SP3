#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include <Windows.h>

#include "settings.h"
#include "hooks.h"
#include "editCamera.h"
#include "FPScap.h"
#include "inSight.h"
#include "modernNameplateDistance.h"
#include "sceneBegin_sceneEnd.h"
#include "screenshot.h"
#include "targeting.h"
#include "weather.h"
#include "worldText.h"

// CVar::Register 0x63db90: the record of a name, made on first use. The client calls the callback with the value
// the record holds when the name already has one (read from Config.wtf), else with the default, and on every set.
typedef int(__fastcall* CVARCALLBACK)(void* cvar, const char* oldValue, const char* newValue, void* argument);
typedef void* (__fastcall* CVARREGISTER)(const char* name, const char* help, uint32_t flags, const char* defaultValue, CVARCALLBACK callback, uint32_t category, uint8_t scriptHidden, void* argument);
static const auto p_cvarRegister = reinterpret_cast<CVARREGISTER>(0x63db90);

// CVar::Set 0x63df50: every caller but the registration passes apply 1, setReset 0, setDefault 0 and force 1
typedef uint32_t(__thiscall* CVARSET)(void* cvar, const char* text, uint8_t apply, uint8_t setReset, uint8_t setDefault, uint8_t force);
static const auto p_cvarSet = reinterpret_cast<CVARSET>(0x63df50);

namespace {
    double number(const char* value) {
        return std::strtod(value, nullptr);
    }

    double clamped(const char* value, double low, double high) {
        const double n = number(value);
        return n < low ? low : n > high ? high : n;
    }

    template<bool* flag>
    void applySwitch(const char* value) {
        *flag = std::atoi(value) != 0;
    }

    // The client calls a callback on every set, the same value too; the fonts are made again only for a change
    void applyFontSize(const char* value) {
        const int size = static_cast<int>(clamped(value, 10.0, 100.0));
        scene_needReloadFont |= size != scene_fontSize;
        scene_fontSize = size;
    }

    void applyFontName(const char* value) {
        scene_needReloadFont |= scene_userSelectedFontName != value;
        scene_userSelectedFontName = value;
    }

    void applyNameplateHeight(const char* value) {
        worldText::nameplateHeight = clamped(value, 0.0, 256.0);
    }

    void applyWowStyleCrit(const char* value) {
        const bool wow = std::atoi(value) != 0;
        scene_needReloadFont |= wow != worldText::wowStyleCrit;
        worldText::wowStyleCrit = wow;
    }

    void applyCritPeakScale(const char* value) {
        worldText::critPeakScale = clamped(value, 100.0, 500.0) / 100.0;
    }

    void applyCritEndScale(const char* value) {
        const double scale = clamped(value, 50.0, 300.0) / 100.0;
        scene_needReloadFont |= scale != worldText::critEndScale;
        worldText::critEndScale = scale;
    }

    void applyCritPopUpTime(const char* value) {
        worldText::critPopUpTime = clamped(value, 10.0, 1000.0) / 1000.0;
    }

    int fpsCap(const char* value) {
        return static_cast<int>(number(value) < 1.0 ? 0.0 : clamped(value, 1.0, 500.0));
    }

    void applyFpsCap(const char* value) {
        fpsCapForeground = fpsCap(value);
    }

    void applyBackgroundFpsCap(const char* value) {
        fpsCapBackground = fpsCap(value);
    }

    template<bool* flag>
    void applyWeather(const char* value) {
        *flag = std::atoi(value) != 0;
        weather_refresh();
    }

    void applyCameraVertical(const char* value) {
        cameraVerticalAddend = static_cast<float>(clamped(value, -1.0, 4.0));
    }

    void applyCameraHorizontal(const char* value) {
        cameraHorizontalAddend = static_cast<float>(clamped(value, -4.0, 4.0));
    }

    void applyCameraPitch(const char* value) {
        cameraPitchAddend = static_cast<float>(clamped(value, 0.0, 0.3));
    }

    void applyRangeCone(const char* value) {
        targetingRangeCone = static_cast<float>(clamped(value, 2.0, 100.0));
    }

    void applyFarRange(const char* value) {
        targetingFarRange = static_cast<float>(clamped(value, 25.0, 61.0));
    }

    void applyBehindThreshold(const char* value) {
        behind_threshold = static_cast<float>(clamped(value, 0.0, 3.14159265358979));
    }

    void applyPerfectScreenshot(const char* value) {
        screenshot_filetype = std::atoi(value) != 0 ? SCREENSHOT_FILETYPE::png : SCREENSHOT_FILETYPE::jpg;
    }

    struct Setting {
        const char* name;
        const char* defaultValue;
        // Null for a setting only the addon reads
        void (*apply)(const char* value);
        void* cvar;
    };

    // The defaults are the ones the settings addon gave before the settings became CVars
    Setting settings[] = {
        { "UXP_ModernNameplateDistance", "1", &applySwitch<&modernNameplateDistance> },
        { "UXP_HideCritterNameplate", "1", &applySwitch<&hideCritterNameplate> },
        { "UXP_PrioritizeTargetNameplate", "0", &applySwitch<&prioritizeTargetNameplate> },
        { "UXP_PrioritizeMarkedNameplate", "0", &applySwitch<&prioritizeMarkedNameplate> },
        { "UXP_NameplateCombatFilter", "0", &applySwitch<&nameplateCombatFilter> },
        { "UXP_ShowInCombatNameplatesNearPlayer", "0", &applySwitch<&showInCombatNameplatesNearPlayer> },

        { "UXP_CameraFollowTarget", "0", &applySwitch<&cameraFollowTarget> },
        { "UXP_CameraOrganicSmooth", "1", &applySwitch<&cameraOrganicSmooth> },
        { "UXP_CameraPinHeight", "0", &applySwitch<&cameraPinHeight> },
        { "UXP_CameraVerticalDisplacement", "0", &applyCameraVertical },
        { "UXP_CameraHorizontalDisplacement", "0", &applyCameraHorizontal },
        { "UXP_CameraPitch", "0", &applyCameraPitch },

        { "UXP_FPSCap", "0", &applyFpsCap },
        { "UXP_BackgroundFPSCap", "60", &applyBackgroundFpsCap },

        { "UXP_WeatherNoRain", "0", &applyWeather<&weather_noRain> },
        { "UXP_WeatherNoSnow", "0", &applyWeather<&weather_noSnow> },
        { "UXP_WeatherNoSandstorm", "0", &applyWeather<&weather_noSandstorm> },

        { "UXP_HideEXPText", "0", &applySwitch<&scene_hideEXPtext> },
        { "UXP_CombatText", "0", &applySwitch<&scene_useXP3combatText> },
        { "UXP_CombatTextFontSize", "40", &applyFontSize },
        { "UXP_CombatTextFont", "Cambria", &applyFontName },
        { "UXP_CombatTextHeight", "55", &applyNameplateHeight },
        { "UXP_WowStyleCrit", "0", &applyWowStyleCrit },
        { "UXP_CritPeakScale", "250", &applyCritPeakScale },
        { "UXP_CritEndScale", "130", &applyCritEndScale },
        { "UXP_CritPopUpTime", "70", &applyCritPopUpTime },

        { "UXP_TargetRangeCone", "2.2", &applyRangeCone },
        { "UXP_TargetFarRange", "41", &applyFarRange },
        { "UXP_TargetInCombatFilter", "1", &applySwitch<&targetingInCombatFilter> },
        { "UXP_BehindThreshold", "1.5708", &applyBehindThreshold },

        { "UXP_PerfectScreenshot", "0", &applyPerfectScreenshot },

        // Bit i turns on the addon's notification for the i-th event of its list
        { "UXP_NotifyFlashEvents", "1023", nullptr },
        { "UXP_NotifySoundEvents", "0", nullptr },
    };

    int __fastcall onSettingChanged(void* cvar, const char* oldValue, const char* newValue, void* argument) {
        const Setting* setting = static_cast<const Setting*>(argument);
        if (setting->apply != nullptr && newValue != nullptr) {
            setting->apply(newValue);
        }
        return 1;
    }
}

bool settings_set(const char* name, const std::string& value) {
    for (Setting& setting : settings) {
        if (std::strcmp(setting.name, name) != 0) {
            continue;
        }
        if (setting.cvar != nullptr) {
            p_cvarSet(setting.cvar, value.c_str(), 1, 0, 0, 1);
        }
        else if (setting.apply != nullptr) {
            setting.apply(value.c_str());
        }
        return true;
    }
    return false;
}

// CheckFunctionPointer 0x42a320: void __fastcall (uint32_t address), which stops the client with "Invalid function
// pointer" for an address outside its .text section. CVar::Set checks a CVar's callback with it before each call, so
// it passes an address in this DLL's image too.
typedef void(__fastcall* CHECKFUNCTIONPOINTER)(uint32_t address);
static CHECKFUNCTIONPOINTER p_original_checkFunctionPointer = NULL;

extern "C" IMAGE_DOS_HEADER __ImageBase;

static void __fastcall detoured_checkFunctionPointer(uint32_t address) {
    const uint32_t start = reinterpret_cast<uint32_t>(&__ImageBase);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const uint8_t*>(&__ImageBase) + __ImageBase.e_lfanew);
    if (address >= start && address - start < nt->OptionalHeader.SizeOfImage) {
        return;
    }
    p_original_checkFunctionPointer(address);
}

// InitializeGlobal 0x402350: int __cdecl (), the client's start-up, which reads Config.wtf before it returns. The
// settings register after it, so a saved value is in its record by then.
typedef int(__cdecl* INITIALIZEGLOBAL)();
static INITIALIZEGLOBAL p_original_initializeGlobal = NULL;

static int __cdecl detoured_initializeGlobal() {
    const int result = p_original_initializeGlobal();
    for (Setting& setting : settings) {
        // Category 4, game; the client copies the default text
        setting.cvar = p_cvarRegister(setting.name, NULL, 0, setting.defaultValue, &onSettingChanged, 4, 0, &setting);
    }
    return result;
}

static const HookRegistration hooks[] = {
    { "CheckFunctionPointer", 0x42a320, &detoured_checkFunctionPointer, &p_original_checkFunctionPointer },
    { "InitializeGlobal", 0x402350, &detoured_initializeGlobal, &p_original_initializeGlobal },
};
