#include <sstream>
#include <string>

#include <Windows.h>

#include "MinHook.h"

#include "hooks.h"
#include "utf8_to_utf16.h"

static void reportFailure(const std::string& action, MH_STATUS status) {
    std::stringstream ss{};
    ss << "Failed to " << action << ": " << MH_StatusToString(status);
    MessageBoxW(NULL, utf8_to_utf16(ss.str()).data(), L"UnitXP Service Pack 3", MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
}

bool installHooks() {
    for (auto* hook = HookRegistration::head(); hook; hook = hook->next) {
        MH_STATUS status = MH_CreateHook(hook->target, hook->hook, hook->original);
        if (status == MH_OK) {
            status = MH_QueueEnableHook(hook->target);
        }
        if (status != MH_OK) {
            reportFailure(std::string("hook ") + hook->name, status);
            return false;
        }
    }

    MH_STATUS status = MH_ApplyQueued();
    if (status != MH_OK) {
        reportFailure("enable the hooks", status);
        return false;
    }
    return true;
}
