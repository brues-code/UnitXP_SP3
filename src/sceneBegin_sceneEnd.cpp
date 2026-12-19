// This file requires to be saved in UTF-8 BOM, as it includes Chinese strings

#include <algorithm>
#include <sstream>

#include <Windows.h>
#include <intrin.h>
#include <d3d9.h>
#include <d3dx9.h>

#include "sceneBegin_sceneEnd.h"
#include "utf8_to_utf16.h"
#include "Vanilla1121_functions.h"
#include "hooks.h"
#include "worldTextSpell.h"

// The fallback face's fonts, and the selected face's, which draw the texts it has every glyph of
static worldText::FontSet scene_fallbackFonts{};
static worldText::FontSet scene_selectedFonts{};
static ID3DXSprite* scene_sprite = NULL;
static std::list<worldText::Floating> floatingTexts{};
static std::unordered_map<uint64_t, worldText::CritsGroup> critsGroups{};
static std::list<worldText::Floating> smallFloatingTexts{};
static bool scene_checkIfD3D = false;
static std::string scene_disableReason{};

// Google Gemini suggests skipping rendering d3dx9 text after a successfull Reset().
// It suggests that the game might need a few frames to finish its GPU initialization.
// https://codeberg.org/konaka/UnitXP_SP3/issues/13 reports this solution works
static int scene_delayDetouredSceneEnd = 2;

// There is one player reporting even with Gemini's delaying render, the game still froze on loading screen on Windows 10 22H2 with DirectX 9
// His loading progress bar was stuck at a quite early stage ( less than 25% )
// We try delaying until the player is in the world (vanilla1121_inWorld)

// It is observed that when using software cursor, sceneEnd() would be called twice per frame
// However as nampower is also hooking into sceneEnd(), so we can't check RET address
// So we hook into gxDevice_scenePresent() which is right before the presenting sceneEnd() to toogle a flag
static bool scene_isPresenting = false;

LPDIRECT3DDEVICE9 scene_lastDXdevice = NULL;
// Every font, for the device loss and reset calls and the unload
static ID3DXFont** const scene_fonts[] = {
    &scene_fallbackFonts.normal, &scene_fallbackFonts.big, &scene_fallbackFonts.smaller, &scene_fallbackFonts.huge,
    &scene_selectedFonts.normal, &scene_selectedFonts.big, &scene_selectedFonts.smaller, &scene_selectedFonts.huge,
};

// The fonts that draw a text: the selected face's when it has every glyph of the text, else the fallback's
static const worldText::FontSet& scene_fontsFor(const std::wstring& text) {
    return utf8_canBeRendered(text) ? scene_selectedFonts : scene_fallbackFonts;
}

static bool scene_fontsLoaded() {
    for (ID3DXFont** font : scene_fonts) {
        if (*font == NULL) {
            return false;
        }
    }
    return true;
}

// True when the device, the sprite and every font are there to draw with
static bool scene_ready() {
    return scene_lastDXdevice != NULL && scene_sprite != NULL && scene_fontsLoaded();
}

bool scene_needReloadFont = false;
bool scene_fontsOnLost = false;
bool scene_needRebuildSprite = false;
bool scene_spriteOnLost = false;
bool scene_isEnabled = false;
bool scene_hideEXPtext = false;
bool scene_schoolColors = false;
int scene_fontSize = 36;
// ChatGPT: Microsoft YaHei is an Unicode font and it exists even on English Windows Vista
const static std::string scene_fallbackFontName{ u8"Microsoft YaHei" };
std::string scene_userSelectedFontName{ scene_fallbackFontName };

D3DXCREATEFFONTW pD3DXCreateFontW = NULL;
D3DXCREATESPRITE pD3DXCreateSprite = NULL;
void scene_init() {
    HMODULE hDLL = NULL;
    for (int ver = 43; ver >= 24; --ver) {
        std::stringstream ss{};
        ss << "d3dx9_" << ver << ".dll";

        hDLL = LoadLibraryA(ss.str().c_str());
        if (hDLL != NULL) {
            break;
        }
    }
    if (hDLL == NULL) {
        scene_disableReason = u8"UnitXP_SP3 requires d3dx9_43.dll to support anti-aliased floating combat text. Please try installing DirectX End-User Runtimes.";
        return;
    }

    pD3DXCreateFontW = reinterpret_cast<D3DXCREATEFFONTW>(GetProcAddress(hDLL, "D3DXCreateFontW"));
    pD3DXCreateSprite = reinterpret_cast<D3DXCREATESPRITE>(GetProcAddress(hDLL, "D3DXCreateSprite"));

    if (pD3DXCreateFontW == NULL || pD3DXCreateSprite == NULL) {
        FreeLibrary(hDLL);
        scene_disableReason = u8"It seems d3dx9 is broken. Please try reinstalling DirectX End-User Runtimes.";
        return;
    }

    scene_isEnabled = true;
}

static bool scene_fontIsOutlineCapable(ID3DXFont* font) {
    return GetOutlineTextMetricsW(font->GetDC(), 0, NULL) != 0;
}

static void scene_fontPreload(ID3DXFont* font) {
    // Visiable ASCII by ChatGPT
    font->PreloadCharacters(0x20, 0x7e);

    // Chinese
    // ChatGPT says: Calling ID3DXFont::PreloadText on a string that contains characters the font cannot render is safe in the sense that the API itself does not document (and there are no common reports of) crashes or undefined memory corruption when characters are unsupported.
    font->PreloadTextW(L"经验值：", 4);
    font->PreloadTextW(L"脱离进入战斗", 6);
    font->PreloadTextW(L"非荣誉击杀", 5);
    font->PreloadTextW(L"未命中", 3);
    font->PreloadTextW(L"闪避", 2);
    font->PreloadTextW(L"招架", 2);
    font->PreloadTextW(L"格挡", 2);
    font->PreloadTextW(L"吸收", 2);
    font->PreloadTextW(L"免疫", 2);
}

static void scene_spriteOnLostDevice() {
    if (scene_sprite != NULL) {
        scene_sprite->OnLostDevice();
    }
    scene_spriteOnLost = true;
}

static bool scene_spriteOnResetDevice() {
    scene_delayDetouredSceneEnd = 2;

    if (scene_sprite != NULL) {
        if (false == SUCCEEDED(scene_sprite->OnResetDevice())) {
            return false;
        }
    }
    scene_spriteOnLost = false;
    return true;
}

void scene_unloadSprite() {
    if (scene_sprite != NULL) {
        scene_sprite->Release();
        scene_sprite = NULL;
    }
}

bool scene_rebuildSprite() {
    if (scene_isEnabled == false) {
        return false;
    }
    else {
        scene_unloadSprite();
    }

    {
        if (scene_sprite == NULL) {
            if (false == SUCCEEDED(pD3DXCreateSprite(scene_lastDXdevice, &scene_sprite))) {
                scene_isEnabled = false;
                scene_disableReason = u8"Failed to build d3dx sprite.";
                return false;
            }
        }
    }

    scene_delayDetouredSceneEnd = 2;
    scene_needRebuildSprite = false;
    return true;
}

static void scene_fontsOnLostDevice() {
    for (ID3DXFont** font : scene_fonts) {
        if (*font != NULL) {
            (*font)->OnLostDevice();
        }
    }
    scene_fontsOnLost = true;
}

static bool scene_fontsOnResetDevice() {
    scene_delayDetouredSceneEnd = 2;

    for (ID3DXFont** font : scene_fonts) {
        if (*font != NULL && false == SUCCEEDED((*font)->OnResetDevice())) {
            return false;
        }
    }
    scene_fontsOnLost = false;
    return true;
}

static void scene_releaseFonts(worldText::FontSet& fonts) {
    for (ID3DXFont** font : { &fonts.normal, &fonts.big, &fonts.smaller, &fonts.huge }) {
        if (*font != NULL) {
            (*font)->Release();
            *font = NULL;
        }
    }
}

void scene_unloadFonts() {
    scene_releaseFonts(scene_fallbackFonts);
    scene_releaseFonts(scene_selectedFonts);
}

static void scene_unload() {
    scene_unloadFonts();
    scene_unloadSprite();
    scene_lastDXdevice = NULL;
    scene_needRebuildSprite = false;
    scene_needReloadFont = false;
    scene_spriteOnLost = false;
    scene_fontsOnLost = false;
}

void scene_end() {
    scene_unload();
    scene_isEnabled = false;
}

// The huge font draws a wow-style crit at its settled size, so it floats sharp; a classic crit only measures itself
// with it
static int scene_hugeFontSize() {
    const int size = scene_fontSize + 15;
    return worldText::wowStyleCrit ? static_cast<int>(size * worldText::critEndScale + 0.5) : size;
}

// Creates a face's fonts, whose normal one must have outlines; false, with none, when D3DX cannot
static bool scene_createFonts(worldText::FontSet& fonts, const std::string& face) {
    const struct {
        ID3DXFont* worldText::FontSet::* font;
        int height;
        UINT weight;
    } kinds[] = {
        { &worldText::FontSet::normal, scene_fontSize, FW_SEMIBOLD },
        { &worldText::FontSet::big, scene_fontSize + 15, FW_BOLD },
        { &worldText::FontSet::smaller, scene_fontSize - 4, FW_SEMIBOLD },
        { &worldText::FontSet::huge, scene_hugeFontSize(), FW_HEAVY },
    };
    const std::wstring faceName = utf8_to_utf16(face);
    for (const auto& kind : kinds) {
        ID3DXFont*& font = fonts.*kind.font;
        if (false == SUCCEEDED(pD3DXCreateFontW(scene_lastDXdevice, kind.height, 0, kind.weight, 1, false, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, PROOF_QUALITY, DEFAULT_PITCH | FF_DONTCARE, faceName.c_str(), &font))) {
            font = NULL;
            scene_releaseFonts(fonts);
            return false;
        }
        scene_fontPreload(font);
    }
    if (false == scene_fontIsOutlineCapable(fonts.normal)) {
        scene_releaseFonts(fonts);
        return false;
    }
    return true;
}

bool scene_reloadFont() {
    if (scene_isEnabled == false) {
        return false;
    }
    scene_unloadFonts();

    if (false == scene_createFonts(scene_fallbackFonts, scene_fallbackFontName)) {
        scene_isEnabled = false;
        scene_disableReason = u8"Failed to load the fallback font, or it is not outline-capable. This is usually due to an incomplete installation of the Windows operating system.";
        return false;
    }

    // A face D3DX cannot make, or one without outlines, gives way to the fallback
    if (false == scene_createFonts(scene_selectedFonts, scene_userSelectedFontName)) {
        scene_userSelectedFontName = scene_fallbackFontName;
        if (false == scene_createFonts(scene_selectedFonts, scene_userSelectedFontName)) {
            return false;
        }
    }
    utf8_reloadRenderRanges(reinterpret_cast<void*>(scene_selectedFonts.normal));

    scene_delayDetouredSceneEnd = 2;
    scene_needReloadFont = false;
    return true;
}

// CGxDeviceD3d::BeginFrame 0x5a1680: void __thiscall (CGxDeviceD3d* this, uint32_t mask)
typedef void(__fastcall* BEGINFRAME)(uint32_t CGxDevice, void* edx, uint32_t mask);
static BEGINFRAME p_original_sceneBegin = NULL;
static void __fastcall detoured_sceneBegin(uint32_t CGxDevice, void* edx, uint32_t unknown) {
    if (scene_isEnabled == false) {
        p_original_sceneBegin(CGxDevice, edx, unknown);
        return;
    }

    if (scene_checkIfD3D == false) {
        static char tempBuffer[64] = {};

        int len = GetClassNameA(vanilla1121_gameWindow(), tempBuffer, 64);
        if (len == 0) {
            p_original_sceneBegin(CGxDevice, edx, unknown);
            return;
        }

        std::string currentAPI{ tempBuffer };

        if (currentAPI.find(u8"D3d") == std::string::npos) {
            scene_isEnabled = false;
            p_original_sceneBegin(CGxDevice, edx, unknown);
            std::stringstream ss{};
            ss << "UnitXP_SP3 supports only the \"direct3d\" renderer. Currently the game is using \"" << currentAPI << "\".";
            scene_disableReason = ss.str();
            return;
        }
        else {
            scene_checkIfD3D = true;
        }
    }

    LPDIRECT3DDEVICE9 gDevice = reinterpret_cast<LPDIRECT3DDEVICE9>(vanilla1121_d3dDevice(vanilla1121_gxDevice()));
    if (gDevice == NULL || (reinterpret_cast<uintptr_t>(gDevice) & 1) != 0) {
        p_original_sceneBegin(CGxDevice, edx, unknown);
        return;
    }

    uintptr_t ret = reinterpret_cast<uintptr_t>(_ReturnAddress());
    retAddressCheck(ret);

    if (ret == 0x5a1a27) {
        // We are at right after IDirect3DDevice9::Present()
        // Leaving the world releases the fonts and the sprite, and drops the texts, whose units and rank badges go
        // with it; the first frame back in it builds the fonts and the sprite again
        static bool wasInWorld = false;
        const bool inWorld = vanilla1121_inWorld();
        if (wasInWorld && inWorld == false) {
            scene_unload();
            floatingTexts.clear();
            smallFloatingTexts.clear();
            critsGroups.clear();
        }
        wasInWorld = inWorld;

        if (gDevice == scene_lastDXdevice && gDevice->TestCooperativeLevel() == D3D_OK) {
            if (scene_needRebuildSprite || scene_needReloadFont) {
                if (scene_needRebuildSprite && scene_spriteOnLost == false) {
                    scene_rebuildSprite();
                }
                if (scene_needReloadFont && scene_fontsOnLost == false) {
                    scene_reloadFont();
                }
            }
        }
        p_original_sceneBegin(CGxDevice, edx, unknown);
        return;
    }

    if (ret == 0x5a256d) {
        // We are in CGxDeviceD3d::IStateSetD3DDefaults()
        if (scene_spriteOnLost) {
            scene_spriteOnResetDevice();
        }
        if (scene_fontsOnLost) {
            scene_fontsOnResetDevice();
        }
        p_original_sceneBegin(CGxDevice, edx, unknown);
        return;
    }

    p_original_sceneBegin(CGxDevice, edx, unknown);
}

// DX9 DEVICE LOSS RULE by ChatGPT:
// OnLostDevice() is ONLY called when TestCooperativeLevel() == D3DERR_DEVICENOTRESET
// NEVER call it when DEVICELOST
// And
// ID3DXFont::OnResetDevice() must be called after IDirect3DDevice9::Reset(), and before any BeginScene().
// 0x599900: a __thiscall on the device that releases its D3D resources
typedef void(__fastcall* RELEASED3DRESOURCES)(uint32_t self, void* edx, int flag);
static RELEASED3DRESOURCES p_original_releaseD3dResources = NULL;
static void __fastcall detoured_releaseD3dResources(uint32_t self, void* edx, int flag) {
    // flag == 0 when d3dDevice->Reset()
    // flag == 1 when DestroyD3dDevice()
    if (flag == 0) {
        scene_fontsOnLostDevice();
        scene_spriteOnLostDevice();
    }
    else if (flag == 1) {
        scene_unload();
    }

    p_original_releaseD3dResources(self, edx, flag);
}

// Moves a list's texts on and draws each that shows where no crit covers it; drops the ones that ended
static void scene_drawTexts(std::list<worldText::Floating>& texts, ID3DXFont* worldText::FontSet::* kind) {
    for (auto it = texts.begin(); it != texts.end();) {
        const int update = it->update((it->m_serif ? scene_selectedFonts : scene_fallbackFonts).*kind, scene_sprite);
        if (update == -1) {
            it = texts.erase(it);
            continue;
        }
        const RECT& rect = it->m_rect;
        const bool covered = std::any_of(critsGroups.begin(), critsGroups.end(), [&rect](const auto& group) {
            return group.second.intersect(rect);
        });
        if (update > 0 && covered == false) {
            it->draw();
        }
        ++it;
    }
}

// CGxDeviceD3d::EndScene 0x5a17a0: void __thiscall (CGxDeviceD3d* this)
typedef void(__fastcall* ENDSCENE)(uint32_t CGxDevice, void* edx);
static ENDSCENE p_original_sceneEnd = NULL;
static void __fastcall detoured_sceneEnd(uint32_t CGxDevice, void* edx) {
    if (vanilla1121_inWorld() == false) {
        p_original_sceneEnd(CGxDevice, edx);
        return;
    }

    if (scene_isPresenting == false) {
        p_original_sceneEnd(CGxDevice, edx);
        return;
    }
    else {
        scene_isPresenting = false;
    }

    if (scene_delayDetouredSceneEnd <= 0
        && *reinterpret_cast<uint32_t*>(CGxDevice + 0x3a38) != NULL
        && scene_isEnabled == true) {
        LPDIRECT3DDEVICE9 dxDevice = reinterpret_cast<LPDIRECT3DDEVICE9>(vanilla1121_d3dDevice(CGxDevice));
        if (dxDevice == NULL || (reinterpret_cast<uintptr_t>(dxDevice) & 1) != 0) {
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }
        if (dxDevice != scene_lastDXdevice) {
            scene_lastDXdevice = dxDevice;
            scene_needReloadFont = true;
            scene_needRebuildSprite = true;
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }

        if (scene_sprite == NULL) {
            scene_needRebuildSprite = true;
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }

        if (scene_spriteOnLost || scene_needRebuildSprite) {
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }

        if (scene_fontsLoaded() == false) {
            scene_needReloadFont = true;
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }

        if (scene_fontsOnLost || scene_needReloadFont) {
            p_original_sceneEnd(CGxDevice, edx);
            return;
        }

        // The crits move first, so the other texts can step aside from where they are this frame; they draw last, on top
        for (auto it = critsGroups.begin(); it != critsGroups.end();) {
            const int update = it->second.update(it->second.m_serif ? scene_selectedFonts : scene_fallbackFonts, scene_sprite);
            if (update == -1) {
                it = critsGroups.erase(it);
                continue;
            }
            it++;
        }

        scene_sprite->Begin(D3DXSPRITE_ALPHABLEND);
        {
            scene_drawTexts(smallFloatingTexts, &worldText::FontSet::smaller);
            scene_drawTexts(floatingTexts, &worldText::FontSet::normal);
            for (auto& group : critsGroups) {
                group.second.draw();
            }
        }
        scene_sprite->End();
    }

    if (scene_delayDetouredSceneEnd > 0) {
        --scene_delayDetouredSceneEnd;
    }

    p_original_sceneEnd(CGxDevice, edx);
}

// Moves every text of a list that the new one overlaps on by the largest overlap, so the new one does not cover them
static void makeRoomFor(const worldText::Floating& newText, std::list<worldText::Floating>& list) {
    int maxOverlapHeight = -1;
    for (auto it = list.begin(); it != list.end(); ++it) {
        RECT r = {};
        if (IntersectRect(&r, &newText.m_rect, &it->m_rect)) {
            maxOverlapHeight = max(maxOverlapHeight, static_cast<int>(r.bottom - r.top));
        }
    }

    if (maxOverlapHeight > 0) {
        for (auto it = list.begin(); it != list.end(); ++it) {
            it->fastForward(maxOverlapHeight);
        }
    }
}

static void sortAddNewFloatingText(worldText::Floating& newText, std::list<worldText::Floating>& list, std::list<worldText::Floating>& secondListToCheck) {
    makeRoomFor(newText, list);
    list.push_back(newText);
    makeRoomFor(newText, secondListToCheck);
}

// The icon of a text of the client's: the honor text's rank badge, else its spell's icon while spell icons are on
static worldText::Icon scene_textIcon(int type, const uint32_t* icon, uint32_t spell) {
    if (type == 5) {
        return icon != NULL ? worldText::rankBadge(*icon) : worldText::Icon{};
    }
    return worldText::spellIcons ? worldTextSpell_icon(spell) : worldText::Icon{};
}

// PLAYERNAMEDESC::AddWorldText 0x6c73f0: void __thiscall (PLAYERNAMEDESC* this, uint32_t category, const char* text, const uint32_t* color, const uint32_t* icon)
// A null color takes the category's default colour. A colour is 0xAARRGGBB; the client copies it.
typedef void(__fastcall* ADDWORLDTEXT)(uint32_t self, void* edx, int type, char const* text, const uint32_t* color, const uint32_t* icon);
static ADDWORLDTEXT p_original_createWorldText = NULL;
bool scene_useXP3combatText = false;
static void __fastcall detoured_createWorldText(uint32_t self, void* edx, int type, char const* text, const uint32_t* color, const uint32_t* icon) {
    if (scene_hideEXPtext && type == 4) {
        return;
    }

    // A spell's text takes its school's colour, in the client's text as in ours
    const uint32_t spell = worldTextSpell_current();
    uint32_t schoolColor = 0;
    if (scene_schoolColors && worldTextSpell_schoolColor(spell, schoolColor)) {
        color = &schoolColor;
    }

    // The client draws the text itself while ours is off or not ready
    if (!scene_useXP3combatText || !vanilla1121_inWorld() || !scene_isEnabled || !scene_ready()) {
        p_original_createWorldText(self, edx, type, text, color, icon);
        return;
    }

    uint64_t stickToGUID = *reinterpret_cast<uint64_t*>(self + 0x10);
    if (stickToGUID == 0) {
        stickToGUID = vanilla1121_playerGUID();
    }

    std::wstring wideText = utf8_to_utf16(text);
    const worldText::FontSet& fonts = scene_fontsFor(wideText);
    const bool serif = &fonts == &scene_selectedFonts;

    // The colour the client would draw: the caller's, else the category's default from the table the
    // text record's constructor reads (six rows of seven dwords at 0xce8828, the colour last)
    uint32_t argb = 0xffffffff;
    if (color != NULL) {
        argb = *color;
    }
    else if (type >= 0 && type <= 5) {
        argb = *reinterpret_cast<const uint32_t*>(0xce8828 + 0x1c * type + 0x18);
    }
    int r = (argb >> 16) & 0xff;
    int g = (argb >> 8) & 0xff;
    int b = argb & 0xff;

    // type:
    // 0 attack/heal
    // 1 absorb
    // 2 crit
    // 3 dodge
    // 4 exp
    // 5 honor, whose icon holds the PvP rank of its badge
    switch (type) {
    case 0:
    case 1:
    case 3:
    case 4:
    case 5:
    {
        worldText::Floating newText(std::move(wideText), stickToGUID, r, g, b, 255, worldText::up, fonts.normal, scene_sprite, serif, scene_textIcon(type, icon, spell));
        sortAddNewFloatingText(newText, floatingTexts, smallFloatingTexts);
        return;
    }
    case 2:
    {
        auto it = critsGroups.find(stickToGUID);
        if (it == critsGroups.end()) {
            worldText::CritsGroup newGroup(stickToGUID, fonts, scene_sprite, serif);
            it = critsGroups.insert({ stickToGUID, newGroup }).first;
        }

        it->second.add(std::move(wideText), r, g, b, 255, scene_textIcon(type, icon, spell));
        return;
    }
    default:
        // A kind the client has no default colour for; it draws the text itself
        p_original_createWorldText(self, edx, type, text, color, icon);
        return;
    }
}

void scene_addSmallFloatingText(std::string text, int r, int g, int b, int a, worldText::FLOATING_DIRECTION direction) {
    if (vanilla1121_inWorld() == false) {
        return;
    }
    if (scene_isEnabled == false) {
        return;
    }
    if (scene_ready() == false) {
        return;
    }

    std::wstring wideText = utf8_to_utf16(text);
    const worldText::FontSet& fonts = scene_fontsFor(wideText);
    const bool serif = &fonts == &scene_selectedFonts;

    worldText::Floating newText(std::move(wideText), vanilla1121_playerGUID(), r, g, b, a, direction, fonts.smaller, scene_sprite, serif);
    sortAddNewFloatingText(newText, smallFloatingTexts, floatingTexts);
}

void scene_addCritText(std::string text, int r, int g, int b, int a) {
    if (vanilla1121_inWorld() == false) {
        return;
    }
    if (scene_isEnabled == false) {
        return;
    }
    if (scene_ready() == false) {
        return;
    }

    std::wstring wideText = utf8_to_utf16(text);
    const worldText::FontSet& fonts = scene_fontsFor(wideText);
    const bool serif = &fonts == &scene_selectedFonts;

    uint64_t player = vanilla1121_playerGUID();

    auto it = critsGroups.find(player);
    if (it == critsGroups.end()) {
        worldText::CritsGroup newGroup(player, fonts, scene_sprite, serif);
        it = critsGroups.insert({ player, newGroup }).first;
    }

    it->second.add(std::move(wideText), r, g, b, a);
}

// CGxDevice::PresentFrame 0x592430: void __thiscall (CGxDevice* this, uint32_t mask)
typedef void(__fastcall* PRESENTFRAME)(void* self, void* edx, int mask);
static PRESENTFRAME p_original_gxDevice_scenePresent = NULL;
static void __fastcall detoured_gxDevice_scenePresent(void* self, void* edx, int unknown) {
    p_original_gxDevice_scenePresent(self, edx, unknown);
    scene_isPresenting = true;
    return;
}

std::string scene_debugText() {
    std::stringstream ss{};

    if (vanilla1121_inWorld() == false) {
        ss << "Player is not in world" << std::endl;
    }

    LPDIRECT3DDEVICE9 gDevice = reinterpret_cast<LPDIRECT3DDEVICE9>(vanilla1121_d3dDevice(vanilla1121_gxDevice()));

    ss << "Fonts and Sprite state: " << reinterpret_cast<uint32_t>(gDevice) << "=" << reinterpret_cast<uint32_t>(scene_lastDXdevice) << " " << scene_spriteOnLost << " " << scene_needRebuildSprite << " " << scene_fontsOnLost << " " << scene_needReloadFont << " " << scene_delayDetouredSceneEnd << std::endl;

    if (scene_disableReason.length() > 0) {
        ss << scene_disableReason << std::endl;
    }

    return ss.str();
}

static const HookRegistration hooks[] = {
    { "CGxDeviceD3d::BeginFrame", 0x5a1680, &detoured_sceneBegin, &p_original_sceneBegin },
    { "CGxDeviceD3d::EndScene", 0x5a17a0, &detoured_sceneEnd, &p_original_sceneEnd },
    { "CGxDevice::PresentFrame", 0x592430, &detoured_gxDevice_scenePresent, &p_original_gxDevice_scenePresent },
    { "the D3D resource release", 0x599900, &detoured_releaseD3dResources, &p_original_releaseD3dResources },
    { "PLAYERNAMEDESC::AddWorldText", 0x6c73f0, &detoured_createWorldText, &p_original_createWorldText },
};
