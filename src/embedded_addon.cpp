// The UnitXP_SP3_Addon addon, embedded in the DLL. The client loads it from the DLL instead of from
// Interface\AddOns, so the settings UI always matches this DLL and a user's old copy never loads.
//
// How:
//
//   1. The build embeds each of the addon's files (embed/UnitXP_SP3_Addon) as an RCDATA resource and
//      generates a manifest of their paths (cmake/embed_addon.cmake).
//
//   2. A hook on the client's file reader, SFile::Load, serves every path under
//      Interface\AddOns\UnitXP_SP3_Addon\ from the resources, in a Storm buffer that the caller frees as
//      it frees any file it reads. A path the DLL does not have reads as missing, so a file of an old copy
//      on disk never loads. The file-exists check, SFileExistsEx, answers the same way. The toc, the Lua
//      and XML files and Bindings.xml all load through these two.
//
//   3. A pre-hook on the addon scan registers the addon from its toc before the scan runs. The registry
//      is empty there, so the addon is the first record. When the scan reaches a UnitXP_SP3_Addon folder
//      on disk, RegisterAddOn finds the name already registered and skips it.
//
// The addon shows in the AddOns list like an installed one, so a user can still disable it there.
//
// To work on the addon from disk, create an empty `.unitxp-dev` file in Interface\AddOns\UnitXP_SP3_Addon.
// The disk folder then serves every file, as an installed addon's does.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <Windows.h>

#include "embedded_addon.h"
#include "hooks.h"

// The linker's base of this DLL's image, which is its HMODULE
extern "C" IMAGE_DOS_HEADER __ImageBase;
static const HMODULE self = reinterpret_cast<HMODULE>(&__ImageBase);

// SFile::Load 0x648620: reads a whole file into a new Storm buffer with extra zeroed bytes after it,
// which the caller frees with SMemFree; 1 on success
typedef uint32_t(__stdcall* SFILE_LOAD)(void* archive, const char* name, void** buffer, uint32_t* size, uint32_t extra, uint32_t flags, void* overlapped);
static SFILE_LOAD p_original_sFileLoad = NULL;

// SFileExistsEx 0x648a30: 1 when a name resolves
typedef int32_t(__stdcall* SFILEEXISTSEX)(const char* name, uint32_t flags);
static SFILEEXISTSEX p_original_sFileExistsEx = NULL;

// ScanAddOns 0x51c760, which empties the add-on registry and registers every add-on found
typedef void(__cdecl* SCANADDONS)();
static SCANADDONS p_original_scanAddOns = NULL;

// RegisterAddOn 0x51c9b0: registers an add-on by folder name from its toc, unless one of that name already is
typedef void(__fastcall* REGISTERADDON)(const char* name);
static const auto p_registerAddOn = reinterpret_cast<REGISTERADDON>(0x51c9b0);

// SMemAlloc 0x6462e0
typedef void* (__stdcall* SMEMALLOC)(size_t size, const char* file, int line, int flags);
static const auto p_sMemAlloc = reinterpret_cast<SMEMALLOC>(0x6462e0);

// Set by the addon scan when the disk folder has the developer marker
static bool serveFromDisk = false;

static char foldPathChar(char c) {
    if (c == '/') {
        return '\\';
    }
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

// The rest of path past prefix, compared ignoring case and slash direction; NULL when path does not start with it
static const char* skipPathPrefix(const char* path, const char* prefix) {
    for (; *prefix; ++path, ++prefix) {
        if (foldPathChar(*path) != foldPathChar(*prefix)) {
            return NULL;
        }
    }
    return path;
}

static bool samePath(const char* a, const char* b) {
    for (; foldPathChar(*a) == foldPathChar(*b); ++a, ++b) {
        if (*a == '\0') {
            return true;
        }
    }
    return false;
}

// The part of path after Interface\AddOns\ when it lies in the addon's folder, else NULL
static const char* addonRelativePath(const char* path) {
    if (path == NULL || serveFromDisk) {
        return NULL;
    }
    const char* relative = skipPathPrefix(path, "Interface\\AddOns\\");
    if (relative == NULL) {
        return NULL;
    }
    const char* rest = skipPathPrefix(relative, EmbeddedAddon::kName);
    return rest != NULL && foldPathChar(*rest) == '\\' ? relative : NULL;
}

struct Bytes {
    const void* data;
    size_t size;
};

// The embedded file at a path relative to Interface\AddOns\; {NULL, 0} when the DLL has none
static Bytes findFile(const char* relativePath) {
    const int count = static_cast<int>(sizeof(EmbeddedAddon::kFiles) / sizeof(EmbeddedAddon::kFiles[0]));
    for (int i = 0; i < count; ++i) {
        if (samePath(relativePath, EmbeddedAddon::kFiles[i]) == false) {
            continue;
        }
        HRSRC info = FindResourceA(self, MAKEINTRESOURCEA(EmbeddedAddon::kResourceId + i), RT_RCDATA);
        HGLOBAL handle = info ? LoadResource(self, info) : NULL;
        if (handle == NULL) {
            return { NULL, 0 };
        }
        return { LockResource(handle), SizeofResource(self, info) };
    }
    return { NULL, 0 };
}

static uint32_t __stdcall detoured_sFileLoad(void* archive, const char* name, void** buffer, uint32_t* size, uint32_t extra, uint32_t flags, void* overlapped) {
    const char* relativePath = addonRelativePath(name);
    if (relativePath == NULL) {
        return p_original_sFileLoad(archive, name, buffer, size, extra, flags, overlapped);
    }

    Bytes file = findFile(relativePath);
    if (file.data == NULL) {
        return 0;
    }

    char* copy = static_cast<char*>(p_sMemAlloc(file.size + extra, __FILE__, __LINE__, 0));
    if (copy == NULL) {
        return 0;
    }
    std::memcpy(copy, file.data, file.size);
    std::memset(copy + file.size, 0, extra);
    if (buffer != NULL) {
        *buffer = copy;
    }
    if (size != NULL) {
        *size = static_cast<uint32_t>(file.size);
    }
    return 1;
}

static int32_t __stdcall detoured_sFileExistsEx(const char* name, uint32_t flags) {
    const char* relativePath = addonRelativePath(name);
    if (relativePath == NULL) {
        return p_original_sFileExistsEx(name, flags);
    }
    return findFile(relativePath).data != NULL ? 1 : 0;
}

// Runs at each login, after the client empties the addon registry
static void __cdecl detoured_scanAddOns() {
    char marker[MAX_PATH];
    std::snprintf(marker, sizeof(marker), "Interface\\AddOns\\%s\\.unitxp-dev", EmbeddedAddon::kName);
    serveFromDisk = p_original_sFileExistsEx(marker, 1) != 0;

    p_registerAddOn(EmbeddedAddon::kName);

    p_original_scanAddOns();
}

static const HookRegistration hooks[] = {
    { "SFile::Load", 0x648620, &detoured_sFileLoad, &p_original_sFileLoad },
    { "SFileExistsEx", 0x648a30, &detoured_sFileExistsEx, &p_original_sFileExistsEx },
    { "ScanAddOns", 0x51c760, &detoured_scanAddOns, &p_original_scanAddOns },
};
