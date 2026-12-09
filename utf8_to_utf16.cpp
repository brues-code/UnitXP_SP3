#include <cstdint>
#include <string>
#include <vector>

#include <Windows.h>
#include <d3d9.h>
#include <d3dx9.h>

#include "utf8_to_utf16.h"

// The Unicode ranges the selected font has glyphs for, a GLYPHSET
static std::vector<uint8_t> renderRanges{};

// An invalid sequence, such as a character the client cut at a text's byte limit, becomes U+FFFD
std::wstring utf8_to_utf16(const std::string& utf8) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), NULL, 0);
    std::wstring utf16(size, L'\0');
    if (size > 0) {
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &utf16[0], size);
    }
    return utf16;
}

bool utf8_canBeRendered(const std::wstring& utf16) {
    if (renderRanges.empty()) {
        return false;
    }
    const auto* glyphs = reinterpret_cast<const GLYPHSET*>(renderRanges.data());

    for (wchar_t ch : utf16) {
        bool covered = false;
        for (DWORD ri = 0; ri < glyphs->cRanges && covered == false; ++ri) {
            covered = ch >= glyphs->ranges[ri].wcLow && ch < glyphs->ranges[ri].wcLow + glyphs->ranges[ri].cGlyphs;
        }
        if (covered == false) {
            return false;
        }
    }
    return true;
}

void utf8_reloadRenderRanges(void* d3dxFont) {
    renderRanges.clear();
    if (d3dxFont == NULL) {
        return;
    }

    HDC dc = reinterpret_cast<ID3DXFont*>(d3dxFont)->GetDC();
    const DWORD size = GetFontUnicodeRanges(dc, NULL);
    if (size < sizeof(GLYPHSET)) {
        return;
    }
    renderRanges.resize(size);
    reinterpret_cast<GLYPHSET*>(renderRanges.data())->cbThis = size;
    if (GetFontUnicodeRanges(dc, reinterpret_cast<GLYPHSET*>(renderRanges.data())) == 0) {
        renderRanges.clear();
    }
}
