#include <cstdint>
#include <cstdio>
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

    template<bool* flag>
    void applySwitch(const char* value) {
        *flag = std::atoi(value) != 0;
    }

    // The client calls a callback on every set, the same value too; the fonts are made again only for a change
    void applyFontSize(const char* value) {
        const int size = static_cast<int>(number(value));
        scene_needReloadFont |= size != scene_fontSize;
        scene_fontSize = size;
    }

    void applyFontName(const char* value) {
        scene_needReloadFont |= scene_userSelectedFontName != value;
        scene_userSelectedFontName = value;
    }

    void applyNameplateHeight(const char* value) {
        worldText::nameplateHeight = number(value);
    }

    void applyWowStyleCrit(const char* value) {
        const bool wow = std::atoi(value) != 0;
        scene_needReloadFont |= wow != worldText::wowStyleCrit;
        worldText::wowStyleCrit = wow;
    }

    void applyCritPeakScale(const char* value) {
        worldText::critPeakScale = number(value) / 100.0;
    }

    void applyCritEndScale(const char* value) {
        const double scale = number(value) / 100.0;
        scene_needReloadFont |= scale != worldText::critEndScale;
        worldText::critEndScale = scale;
    }

    void applyCritPopUpTime(const char* value) {
        worldText::critPopUpTime = number(value) / 1000.0;
    }

    // Below 1 frame a second, no cap
    void applyFpsCap(const char* value) {
        fpsCapForeground = static_cast<int>(number(value));
    }

    void applyBackgroundFpsCap(const char* value) {
        fpsCapBackground = static_cast<int>(number(value));
    }

    template<bool* flag>
    void applyWeather(const char* value) {
        *flag = std::atoi(value) != 0;
        weather_refresh();
    }

    void applyCameraVertical(const char* value) {
        cameraVerticalAddend = static_cast<float>(number(value));
    }

    void applyCameraHorizontal(const char* value) {
        cameraHorizontalAddend = static_cast<float>(number(value));
    }

    void applyCameraPitch(const char* value) {
        cameraPitchAddend = static_cast<float>(number(value));
    }

    void applyRangeCone(const char* value) {
        targetingRangeCone = static_cast<float>(number(value));
    }

    void applyFarRange(const char* value) {
        targetingFarRange = static_cast<float>(number(value));
    }

    void applyBehindThreshold(const char* value) {
        behind_threshold = static_cast<float>(number(value));
    }

    void applyPerfectScreenshot(const char* value) {
        screenshot_filetype = std::atoi(value) != 0 ? SCREENSHOT_FILETYPE::png : SCREENSHOT_FILETYPE::jpg;
    }

    struct Setting {
        const char* name;
        const char* defaultValue;
        // Null for a setting only the addon reads
        void (*apply)(const char* value);
        // A number setting's range; the others have min above max
        double min;
        double max;
        void* cvar;

        bool ranged() const {
            return min <= max;
        }
    };

    const double noRange = 1.0;

    // The defaults are the ones the settings addon gave before the settings became CVars
    Setting settings[] = {
        { "UXP_ModernNameplateDistance", "1", &applySwitch<&modernNameplateDistance>, noRange, 0 },
        { "UXP_HideCritterNameplate", "1", &applySwitch<&hideCritterNameplate>, noRange, 0 },
        { "UXP_PrioritizeTargetNameplate", "0", &applySwitch<&prioritizeTargetNameplate>, noRange, 0 },
        { "UXP_PrioritizeMarkedNameplate", "0", &applySwitch<&prioritizeMarkedNameplate>, noRange, 0 },
        { "UXP_NameplateCombatFilter", "0", &applySwitch<&nameplateCombatFilter>, noRange, 0 },
        { "UXP_ShowInCombatNameplatesNearPlayer", "0", &applySwitch<&showInCombatNameplatesNearPlayer>, noRange, 0 },

        { "UXP_CameraFollowTarget", "0", &applySwitch<&cameraFollowTarget>, noRange, 0 },
        { "UXP_CameraOrganicSmooth", "1", &applySwitch<&cameraOrganicSmooth>, noRange, 0 },
        { "UXP_CameraPinHeight", "0", &applySwitch<&cameraPinHeight>, noRange, 0 },
        { "UXP_CameraVerticalDisplacement", "0", &applyCameraVertical, -1.0, 4.0 },
        { "UXP_CameraHorizontalDisplacement", "0", &applyCameraHorizontal, -4.0, 4.0 },
        { "UXP_CameraPitch", "0", &applyCameraPitch, 0.0, 0.3 },

        { "UXP_FPSCap", "0", &applyFpsCap, 0.0, 500.0 },
        { "UXP_BackgroundFPSCap", "60", &applyBackgroundFpsCap, 0.0, 500.0 },

        { "UXP_WeatherNoRain", "0", &applyWeather<&weather_noRain>, noRange, 0 },
        { "UXP_WeatherNoSnow", "0", &applyWeather<&weather_noSnow>, noRange, 0 },
        { "UXP_WeatherNoSandstorm", "0", &applyWeather<&weather_noSandstorm>, noRange, 0 },

        { "UXP_HideEXPText", "0", &applySwitch<&scene_hideEXPtext>, noRange, 0 },
        { "UXP_CombatText", "0", &applySwitch<&scene_useXP3combatText>, noRange, 0 },
        { "UXP_CombatTextFontSize", "40", &applyFontSize, 10.0, 100.0 },
        { "UXP_CombatTextFont", "Cambria", &applyFontName, noRange, 0 },
        { "UXP_CombatTextHeight", "55", &applyNameplateHeight, 0.0, 256.0 },
        { "UXP_CombatTextSpellIcons", "0", &applySwitch<&worldText::spellIcons>, noRange, 0 },
        { "UXP_CombatTextSchoolColors", "0", &applySwitch<&scene_schoolColors>, noRange, 0 },
        { "UXP_WowStyleCrit", "0", &applyWowStyleCrit, noRange, 0 },
        { "UXP_CritPeakScale", "250", &applyCritPeakScale, 100.0, 500.0 },
        { "UXP_CritEndScale", "130", &applyCritEndScale, 50.0, 300.0 },
        { "UXP_CritPopUpTime", "70", &applyCritPopUpTime, 10.0, 1000.0 },

        { "UXP_TargetRangeCone", "2.2", &applyRangeCone, 2.0, 100.0 },
        { "UXP_TargetFarRange", "41", &applyFarRange, 25.0, 61.0 },
        { "UXP_TargetInCombatFilter", "1", &applySwitch<&targetingInCombatFilter>, noRange, 0 },
        { "UXP_BehindThreshold", "1.5708", &applyBehindThreshold, 0.0, 3.14159 },

        { "UXP_PerfectScreenshot", "0", &applyPerfectScreenshot, noRange, 0 },

        // The addon's taskbar flash and sound on its list of events
        { "UXP_NotifyFlash", "1", nullptr, noRange, 0 },
        { "UXP_NotifySound", "0", nullptr, noRange, 0 },
    };

    // A number setting's value as text, clamped into its range
    std::string clampedText(const Setting& setting, const char* value) {
        double n = number(value);
        n = n < setting.min ? setting.min : n > setting.max ? setting.max : n;
        char text[32] = {};
        snprintf(text, sizeof text, "%g", n);
        return text;
    }

    bool inRange(const Setting& setting, const char* value) {
        char* end = nullptr;
        const double n = std::strtod(value, &end);
        return end != value && n >= setting.min && n <= setting.max;
    }

    bool registering = false;

    // Refuses a number setting's value outside its range, which a set from Lua or the console can bring; a value the
    // registration delivers from Config.wtf cannot be refused, so it is clamped
    int __fastcall onSettingChanged(void* cvar, const char* oldValue, const char* newValue, void* argument) {
        const Setting* setting = static_cast<const Setting*>(argument);
        if (newValue == nullptr) {
            return 0;
        }
        if (setting->ranged() && inRange(*setting, newValue) == false) {
            if (registering == false) {
                return 0;
            }
            if (setting->apply != nullptr) {
                setting->apply(clampedText(*setting, newValue).c_str());
            }
            return 1;
        }
        if (setting->apply != nullptr) {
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
        const std::string text = setting.ranged() ? clampedText(setting, value.c_str()) : value;
        if (setting.cvar != nullptr) {
            p_cvarSet(setting.cvar, text.c_str(), 1, 0, 0, 1);
        }
        else if (setting.apply != nullptr) {
            setting.apply(text.c_str());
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
    registering = true;
    for (Setting& setting : settings) {
        // Category 4, game; the client copies the default text
        setting.cvar = p_cvarRegister(setting.name, NULL, 0, setting.defaultValue, &onSettingChanged, 4, 0, &setting);
    }
    registering = false;
    return result;
}

static const HookRegistration hooks[] = {
    { "CheckFunctionPointer", 0x42a320, &detoured_checkFunctionPointer, &p_original_checkFunctionPointer },
    { "InitializeGlobal", 0x402350, &detoured_initializeGlobal, &p_original_initializeGlobal },
};
