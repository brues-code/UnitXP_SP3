#include "weather.h"
#include "hooks.h"

bool weather_noRain = false;
bool weather_noSnow = false;
bool weather_noSandstorm = false;

// SetWeather 0x67baf0: void __thiscall (void* this, int32_t type, float grade, uint8_t smooth)
typedef void(__fastcall* SETWEATHER)(void* self, void* edx, int type, float grade, bool smooth);
static SETWEATHER p_original_setWeather = NULL;

// Types 1, 2 and 3 are rain, snow and sandstorm; 0 is clear.
static void __fastcall detoured_setWeather(void* self, void* edx, int type, float grade, bool smooth) {
    if ((weather_noRain && type == 1) || (weather_noSnow && type == 2) || (weather_noSandstorm && type == 3)) {
        type = 0;
    }
    p_original_setWeather(self, edx, type, grade, smooth);
}

static const HookRegistration hooks[] = {
    { "SetWeather", 0x67baf0, &detoured_setWeather, &p_original_setWeather },
};
