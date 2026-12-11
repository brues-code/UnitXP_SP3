// dllmain.cpp : Defines the entry point for the DLL application.

#include <Windows.h>

#include "MinHook.h"
#include "hooks.h"
#include "editCamera.h"
#include "FPScap.h"
#include "sceneBegin_sceneEnd.h"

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
