#include <cstdint>

#include <Windows.h>

#include "coffTimeDateStamp.h"

// The linker's base of this DLL's image
extern "C" IMAGE_DOS_HEADER __ImageBase;

double coffTimeDateStamp() {
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const uint8_t*>(&__ImageBase) + __ImageBase.e_lfanew);
    return static_cast<double>(nt->FileHeader.TimeDateStamp);
}
