#pragma comment(lib, "winmm.lib")

#include <string>

using namespace std;

#include "Windows.h"
#include "winuser.h"
#include "processthreadsapi.h"
#include "mmsystem.h"

#include "Vanilla1121_functions.h"
#include "notifyOS.h"

void flashTaskbarIcon() {
    if (vanilla1121_gameInForeground() == true) {
        return;
    }

    FLASHWINFO param = {};
    param.cbSize = sizeof(FLASHWINFO);
    param.hwnd = vanilla1121_gameWindow();
    param.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
    param.uCount = 0u;
    param.dwTimeout = 0u;

    FlashWindowEx(&param);
}

// Plays one of Windows' sound aliases, by name, while the game is in the background
bool playSystemSound(const string soundName) {
    if (vanilla1121_gameInForeground() == true) {
        return false;
    }

    if (soundName == "SystemAsterisk"
        || soundName == "SystemDefault"
        || soundName == "SystemExclamation"
        || soundName == "SystemExit"
        || soundName == "SystemHand"
        || soundName == "SystemQuestion"
        || soundName == "SystemStart"
        || soundName == "SystemWelcome") {

        return PlaySoundA(soundName.c_str(), NULL, SND_ALIAS | SND_ASYNC);
    }
    return false;
}
