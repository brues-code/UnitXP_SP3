#include <cstdlib>
#include <string>

#include <Windows.h>
#include <d3d9.h>
#include <d3dx9.h>

#include "utf8_to_utf16.h"

static LPGLYPHSET renderRanges = NULL;

void utf8_clearRenderRanges() {
    if (renderRanges != NULL) {
        std::free(renderRanges);
        renderRanges = NULL;
    }
}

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
    if (renderRanges == NULL) {
        return false;
    }

    for (wchar_t ch : utf16) {
        bool flag = false;
        for (DWORD ri = 0; ri < renderRanges->cRanges; ++ri) {
            wchar_t start = renderRanges->ranges[ri].wcLow;
            uint32_t total = renderRanges->ranges[ri].cGlyphs;
            if (ch >= start && ch < start + total) {
                flag = true;
                break;
            }
        }
        if (flag == false) {
            return false;
        }
    }

    return true;
}

void utf8_reloadRenderRanges(void* d3dxFont) {
    if (d3dxFont == NULL) {
        return;
    }
    utf8_clearRenderRanges();
    
    ID3DXFont* font = reinterpret_cast<ID3DXFont*>(d3dxFont);

    DWORD size = GetFontUnicodeRanges(font->GetDC(), NULL);
    // This comparison is to hint static analyzer that there isn't buffer overrun on renderRanges
    if (size < sizeof(GLYPHSET)) {
        return;
    }
    renderRanges = reinterpret_cast<LPGLYPHSET>(std::malloc(size));
    if (renderRanges == NULL) {
        return;
    }
    renderRanges->cbThis = size;

    DWORD ret = GetFontUnicodeRanges(font->GetDC(), renderRanges);
    if (ret == 0) {
        utf8_clearRenderRanges();
        return;
    }
}
