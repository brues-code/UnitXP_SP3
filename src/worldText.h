#pragma once

#include <optional>
#include <string>
#include <utility>

#include <Windows.h>
#include <d3dx9.h>

#include "performanceProfiling.h"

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

    class Floating {
    public:
        // rankBadge, 5 to 19, draws that PvP rank's badge left of the text, as the client's honor text does
        Floating(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, FLOATING_DIRECTION direction, ID3DXFont* font, ID3DXSprite* sprite, bool serif, uint32_t rankBadge = 0);

        // Return 1 = draw; 0 = invisible; -1 = end
        // The fonts and the sprite come with each update, as a device reset makes them again
        int update(ID3DXFont* font, ID3DXSprite* sprite);
        void draw();
        void fastForward(int ffDistance);

        RECT m_rect;
        bool m_serif;
    private:
        std::wstring m_text;
        uint64_t m_stickToGUID;
        uint64_t m_playerGUID;
        int m_r;
        int m_g;
        int m_b;
        int m_a;
        ID3DXFont* m_font;
        ID3DXSprite* m_sprite;
        LARGE_INTEGER m_startTime;
        int m_width;
        int m_height;
        LARGE_INTEGER m_timingPrecision;
        double m_totalTime;
        double m_fadeOutTime;
        int m_floatingDistance;
        int m_shadowWeight;
        double m_arcRadius;
        int m_arcTowardsRight;
        double m_nameplatesOffset;
        FLOATING_DIRECTION m_direction;
        uint32_t m_rankBadge;

        // The default copy constructor won't increase this, but we don't need it anyway.
        static uint64_t m_instanceCount;

        // Additional alpha blending
        double m_alpha;
    };

    class Crit {
    public:
        Crit(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, const FontSet& fonts, ID3DXSprite* sprite);

        // Return 1 = draw; 0 = invisible; -1 = end
        // The fonts and the sprite come with each update, as a device reset makes them again
        int update(const FontSet& fonts, ID3DXSprite* sprite);

        void draw();
        void push(int toX, int toY);

        // The ways a crit moves: each sets the font, format, alpha and scale and gives the offset from its anchor
        void classicAnimation(double frames, int& offsetX, int& offsetY);
        void popAnimation(double seconds, int& offsetY);
        bool intersect(const RECT& rect) const;

        RECT m_rect;
    private:
        std::wstring m_text;
        uint64_t m_stickToGUID;
        uint64_t m_playerGUID;
        int m_r;
        int m_g;
        int m_b;
        int m_a;

        // Additional alpha blending
        double m_alpha;
        // The draw scale, as a multiple of the big font's size
        double m_scale;
        FontSet m_fonts;
        ID3DXFont* m_fontDraw;
        ID3DXSprite* m_sprite;
        LARGE_INTEGER m_startTime;
        LARGE_INTEGER m_timingPrecision;
        double m_totalTime;
        double m_fadeOutTime;
        double m_nameplatesOffset;
        int m_shadowWeight;
        int m_floatingDistance;
        int m_width;
        int m_height;
        DWORD m_drawFormat;
        int m_pushStartX;
        int m_pushStartY;
        int m_pushEndX;
        int m_pushEndY;
        LARGE_INTEGER m_pushStartTime;
    };

    // The crits over one unit: the newest in the centre, and up to six older ones pushed aside around it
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
