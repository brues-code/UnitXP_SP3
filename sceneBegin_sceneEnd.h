#pragma once

#include <unordered_map>
#include <list>
#include <string>

#include <d3d9.h>

#include "worldText.h"

typedef HRESULT(WINAPI* D3DXCREATEFFONTW)(
    LPDIRECT3DDEVICE9       pDevice,
    INT                     Height,
    UINT                    Width,
    UINT                    Weight,
    UINT                    MipLevels,
    BOOL                    Italic,
    DWORD                   CharSet,
    DWORD                   OutputPrecision,
    DWORD                   Quality,
    DWORD                   PitchAndFamily,
    LPCWSTR                 pFaceName,
    LPD3DXFONT* ppFont);
typedef HRESULT(WINAPI* D3DXCREATESPRITE)(
    LPDIRECT3DDEVICE9   pDevice,
    LPD3DXSPRITE* ppSprite);

extern D3DXCREATEFFONTW pD3DXCreateFontW;
extern D3DXCREATESPRITE pD3DXCreateSprite;
extern bool scene_isEnabled;
extern bool scene_useXP3combatText;
extern bool scene_hideEXPtext;
extern int scene_fontSize;
extern LPDIRECT3DDEVICE9 scene_lastDXdevice;
extern std::string scene_userSelectedFontName;
// It seems d3d9 would crash if call reloadFont() between BeginScene() and EndScene(), so here is a bool switch to delay reloadFont() till Present() is done.
extern bool scene_needReloadFont;
extern bool scene_fontsOnLost;
extern bool scene_needRebuildSprite;
extern bool scene_spriteOnLost;
extern bool scene_needUnload;
extern int scene_inWorld;
void scene_init();
void scene_end();
void scene_unloadFonts();
void scene_unloadSprite();
bool scene_reloadFont();
bool scene_rebuildSprite();
void scene_addSmallFloatingText(std::string text, int r, int g, int b, int a, worldText::FLOATING_DIRECTION direction);
void scene_addCritText(std::string text, int r, int g, int b, int a);
std::string scene_debugText();

void scene_onPlayerEnteringWorld();
void scene_onPlayerLeavingWorld();
