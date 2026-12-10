#pragma once

#include <optional>
#include <string>
#include <utility>

#include <Windows.h>
#include <d3dx9.h>

#include "performanceProfiling.h"
#include "Vanilla1121_functions.h"

namespace worldText {
    extern const int animationFPS;
    extern double nameplateHeight;

    // Crits pop like the stock client's instead of fading in and shaking: they grow to critPeakScale over
    // critPopUpTime seconds, settle to critEndScale and float up. The scales are of the big font's size; the huge
    // font is made at critEndScale of it, so a settled crit draws at its own size.
    extern bool wowStyleCrit;
    extern double critPeakScale;
    extern double critEndScale;
    extern double critPopUpTime;

    enum FLOATING_DIRECTION { up, down, arc };

    // A face's fonts: normal for the texts, big for classic crits, smaller for the addon's small texts and huge for
    // wow-style crits
    struct FontSet {
        ID3DXFont* normal = NULL;
        ID3DXFont* big = NULL;
        ID3DXFont* smaller = NULL;
        ID3DXFont* huge = NULL;
    };

    // What a floating text and a crit share: the text and its colour, the unit it hangs over, its timing, and its
    // place on the screen
    class Text {
    public:
        // Where the text draws this frame
        RECT m_rect;

    protected:
        // Measures the text with measureFont. It ends totalTime seconds after it starts, fading out from fadeOutTime.
        Text(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, double totalTime, double fadeOutTime, ID3DXFont* measureFont);

        // True once the text's time is up
        bool ended(const LARGE_INTEGER& now) const;
        // The time since the text started, in steps of the animation's frame rate
        double frames(const LARGE_INTEGER& now) const;
        double seconds(const LARGE_INTEGER& now) const;

        // The screen point the text hangs from: over the unit's head, capped at 4 yards, and lifted by the nameplate
        // offset scaled by how much farther from the camera the unit is than the player; over the player, at
        // 1/selfHeightDivisor of its height. Returns the unit, or 0 when it is gone or the point is off the screen.
        uint32_t anchor(float selfHeightDivisor, C3Vector& screen) const;
        // Puts the text's bottom centre at the anchor, moved by (dx, dy)
        void place(const C3Vector& anchor, int dx, int dy);
        // Draws the text with its shadow, below and right of the player's own texts and above and right of a unit's
        void drawWithShadow(ID3DXFont* font, DWORD format);

        std::wstring m_text;
        uint64_t m_stickToGUID;
        uint64_t m_playerGUID;
        int m_r;
        int m_g;
        int m_b;
        int m_a;
        // Additional alpha blending
        double m_alpha;
        ID3DXSprite* m_sprite;
        LARGE_INTEGER m_startTime;
        LARGE_INTEGER m_timingPrecision;
        double m_totalTime;
        double m_fadeOutTime;
        int m_width;
        int m_height;
        // Screen pixels to one pixel of the client's 768-pixel-high interface
        double m_screenScale;
        double m_nameplatesOffset;
        int m_floatingDistance;
    };

    class Floating : public Text {
    public:
        // rankBadge, 5 to 19, draws that PvP rank's badge left of the text, as the client's honor text does
        Floating(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, FLOATING_DIRECTION direction, ID3DXFont* font, ID3DXSprite* sprite, bool serif, uint32_t rankBadge = 0);

        // Return 1 = draw; 0 = invisible; -1 = end
        // The fonts and the sprite come with each update, as a device reset makes them again
        int update(ID3DXFont* font, ID3DXSprite* sprite);
        void draw();
        void fastForward(int ffDistance);

        bool m_serif;
    private:
        ID3DXFont* m_font;
        double m_arcRadius;
        int m_arcTowardsRight;
        FLOATING_DIRECTION m_direction;
        uint32_t m_rankBadge;

        // The default copy constructor won't increase this, but we don't need it anyway.
        static uint64_t m_instanceCount;
    };

    class Crit : public Text {
    public:
        Crit(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, const FontSet& fonts, ID3DXSprite* sprite);

        // Return 1 = draw; 0 = invisible; -1 = end
        // The fonts and the sprite come with each update, as a device reset makes them again
        int update(const FontSet& fonts, ID3DXSprite* sprite);

        void draw();
        void push(int toX, int toY);
        bool intersect(const RECT& rect) const;

    private:
        // The ways a crit moves: each sets the font, format, alpha and scale and gives the offset from its anchor
        void classicAnimation(double frames, int& offsetX, int& offsetY);
        void popAnimation(double seconds, int& offsetY);

        // The draw scale, as a multiple of the big font's size
        double m_scale;
        FontSet m_fonts;
        ID3DXFont* m_fontDraw;
        DWORD m_drawFormat;
        int m_pushEndX;
        int m_pushEndY;
        LARGE_INTEGER m_pushStartTime;
    };

    class CritsGroup {
    public:
        CritsGroup(uint64_t stickToGUID, const FontSet& fonts, ID3DXSprite* sprite, bool serif);

        // Return 1 = going on; -1 = end, when every crit has ended
        // The fonts and the sprite come with each update, as a device reset makes them again
        int update(const FontSet& fonts, ID3DXSprite* sprite);

        // Draws the crits the last update found visible
        void draw();
        bool intersect(const RECT& rect) const;
        void add(std::wstring text, int r, int g, int b, int a);

        bool m_serif;
    private:
        struct Placed {
            Crit crit;
            // What the crit's last update found
            bool visible;
        };

        // The centre, then left and right beside it, above it and below it
        static const int slotCount = 7;

        uint64_t m_stickToGUID;
        FontSet m_fonts;
        ID3DXSprite* m_sprite;
        std::optional<Placed> m_slots[slotCount];
        int m_pushWidth;
        int m_pushHeight;
    };
}
