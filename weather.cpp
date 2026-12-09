#include "weather.h"
#include "hooks.h"

bool weather_noRain = false;
bool weather_noSnow = false;
bool weather_noSandstorm = false;

// SetWeather 0x67baf0: void __thiscall (void* this, int32_t type, float grade, uint8_t smooth). The weather message
// 0x2f4 calls it on the manager at 0xc6326c; the grade goes on driving the sky's storm darkening and the
// type picks the particles, so turning a type away keeps the sky and drops the particles.
typedef void(__fastcall* SETWEATHER)(void* self, void* edx, int type, float grade, bool smooth);
static SETWEATHER p_original_setWeather = NULL;

// The type the server last sent, before the switches turned it away.
static int serverType = 0;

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
    }
    p_original_setWeather(self, edx, allowedType(type), grade, smooth);
}

// Sets the server's weather again through the switches, fading the particles out or in, so a switch takes effect
// now instead of at the next weather message. The manager's target grade, its first field, is the server's last
// grade; a world load resets it to 0, which also marks serverType as stale.
void weather_refresh() {
    void* manager = *reinterpret_cast<void**>(0xc6326c);
    if (manager == NULL) {
        return;
    }
    float grade = *reinterpret_cast<float*>(manager);
    if (grade > 0.0f) {
        p_original_setWeather(manager, NULL, allowedType(serverType), grade, true);
    }
}

static const HookRegistration hooks[] = {
    { "SetWeather", 0x67baf0, &detoured_setWeather, &p_original_setWeather },
};
