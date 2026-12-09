#include "weather.h"
#include "hooks.h"

bool weather_noRain = false;
bool weather_noSnow = false;
bool weather_noSandstorm = false;

// SetWeather 0x67baf0: void __thiscall (void* this, int32_t type, float grade, uint8_t smooth). The weather message
// 0x2f4 calls it on the manager at 0xc6326c; the grade goes on driving the sky's storm darkening and the
// type picks the particles, so turning a type away keeps the sky and drops the particles and their sound.
typedef void(__fastcall* SETWEATHER)(void* self, void* edx, int type, float grade, bool smooth);
static SETWEATHER p_original_setWeather = NULL;

// The type the server last sent, before the switches turned it away, and the type the client was given.
static int serverType = 0;
static int appliedType = 0;

// Types 1, 2 and 3 are rain, snow and sandstorm; 0 is clear.
static int allowedType(int type) {
    if ((weather_noRain && type == 1) || (weather_noSnow && type == 2) || (weather_noSandstorm && type == 3)) {
        return 0;
    }
    return type;
}

static void __fastcall detoured_setWeather(void* self, void* edx, int type, float grade, bool smooth) {
    if (type >= 0 && type < 4) {
        serverType = type;
        appliedType = allowedType(type);
    }
    p_original_setWeather(self, edx, allowedType(type), grade, smooth);
}

// SetWeatherAmbience 0x4586b0: void __fastcall (uint32_t sound). The weather message calls it right after SetWeather
// with the weather's ambience loop, which plays in place of the zone's; a world load passes 0.
typedef void(__fastcall* SETWEATHERAMBIENCE)(uint32_t sound);
static SETWEATHERAMBIENCE p_original_setWeatherAmbience = NULL;

// The ambience the server last sent with its weather.
static uint32_t serverSound = 0;

static uint32_t allowedSound() {
    return allowedType(serverType) == serverType ? serverSound : 0;
}

static void __fastcall detoured_setWeatherAmbience(uint32_t sound) {
    serverSound = sound;
    p_original_setWeatherAmbience(allowedSound());
}

// Sets the server's weather and its ambience again through the switches, fading the particles and the sound out or
// in, so a switch takes effect now instead of at the next weather message. Both do nothing when the switches leave
// them as they are. The manager's target grade, its first field, is the server's last grade; a world load resets
// it to 0, which also marks serverType as stale.
void weather_refresh() {
    p_original_setWeatherAmbience(allowedSound());
    void* manager = *reinterpret_cast<void**>(0xc6326c);
    if (manager == NULL || allowedType(serverType) == appliedType) {
        return;
    }
    float grade = *reinterpret_cast<float*>(manager);
    if (grade > 0.0f) {
        appliedType = allowedType(serverType);
        p_original_setWeather(manager, NULL, appliedType, grade, true);
    }
}

static const HookRegistration hooks[] = {
    { "SetWeather", 0x67baf0, &detoured_setWeather, &p_original_setWeather },
    { "SetWeatherAmbience", 0x4586b0, &detoured_setWeatherAmbience, &p_original_setWeatherAmbience },
};
