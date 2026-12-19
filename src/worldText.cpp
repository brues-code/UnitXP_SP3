#define _USE_MATH_DEFINES
#include <cmath>
#include <random>

#include <Windows.h>

#include "worldText.h"
#include "Vanilla1121_functions.h"
#include "inSight.h"
#include "distanceBetween.h"

const int worldText::animationFPS = 180;
uint64_t worldText::Floating::m_instanceCount = 0;
double worldText::nameplateHeight = 55.0f;
bool worldText::wowStyleCrit = false;
double worldText::critPeakScale = 2.5;
double worldText::critEndScale = 1.3;
double worldText::critPopUpTime = 0.07;
bool worldText::spellIcons = false;

// The interface scale: uiScale while useUiScale is on, else 1
static float interfaceScale() {
    if (vanilla1121_cvarFloat("useUiScale", 0.0f) > 0.0f) {
        const float scale = vanilla1121_cvarFloat("uiScale", 1.0f);
        if (scale > 0.0f) {
            return scale;
        }
    }
    return 1.0f;
}

// One of the 15 badges the client loads at world entry into s_rankBadgeTextures 0xce88dc for its honor text
worldText::Icon worldText::rankBadge(uint32_t rank) {
    if (rank < 5 || rank > 19) {
        return {};
    }
    return { reinterpret_cast<void* const*>(0xce88dc)[rank - 5], 0.0f };
}

// The Direct3D texture of a client texture. GetTextureDeviceObject 0x44acf0 gives its device texture, waiting for
// its file, and the Direct3D device's LoadTexture 0x5a0d70 creates and uploads the Direct3D texture, at +0x48, when
// the client has not drawn the texture yet. Null when there is none.
static IDirect3DTexture9* deviceTexture(void* texture) {
    if (texture == NULL) {
        return NULL;
    }
    typedef uint8_t* (__fastcall* GETTEXTUREDEVICEOBJECT)(void* texture, uint32_t load, void* callback);
    uint8_t* gxTex = reinterpret_cast<GETTEXTUREDEVICEOBJECT>(0x44acf0)(texture, 1, NULL);
    if (gxTex == NULL) {
        return NULL;
    }
    // +0 marks new pixels, +1 a Direct3D texture still to create
    if (gxTex[0] != 0 || gxTex[1] != 0 || *reinterpret_cast<IDirect3DTexture9**>(gxTex + 0x48) == NULL) {
        typedef void(__thiscall* LOADTEXTURE)(uint32_t device, uint8_t* texture);
        reinterpret_cast<LOADTEXTURE>(0x5a0d70)(vanilla1121_gxDevice(), gxTex);
    }
    return *reinterpret_cast<IDirect3DTexture9**>(gxTex + 0x48);
}

// A sprite transform that scales by scale and then moves by (x, y)
static D3DMATRIX scaleAndMove(float scale, float x, float y) {
    D3DMATRIX transform = {};
    transform._11 = scale;
    transform._22 = scale;
    transform._33 = 1.0f;
    transform._44 = 1.0f;
    transform._41 = x;
    transform._42 = y;
    return transform;
}

worldText::Text::Text(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, Icon icon, double totalTime, double fadeOutTime, ID3DXFont* measureFont)
    : m_text(std::move(text)), m_icon(icon), m_stickToGUID(stickToGUID), m_playerGUID(vanilla1121_playerGUID()), m_r(r), m_g(g), m_b(b), m_a(a),
    m_alpha(1.0), m_sprite(NULL), m_totalTime(totalTime), m_fadeOutTime(fadeOutTime) {
    QueryPerformanceCounter(&m_startTime);
    m_timingPrecision.QuadPart = getPerformanceCounterFrequency().QuadPart / animationFPS;

    SetRect(&m_rect, 0, 0, 1, 1);
    m_height = measureFont->DrawTextW(NULL, m_text.c_str(), -1, &m_rect, DT_LEFT | DT_CALCRECT, D3DCOLOR_XRGB(r, g, b));
    m_width = m_rect.right;

    const RECT window = vanilla1121_gameClientRect();
    m_screenScale = (window.bottom - window.top) / 768.0 / interfaceScale();
    m_nameplatesOffset = nameplateHeight * m_screenScale;

    // Half the client's, and half as far again over the player
    m_floatingDistance = static_cast<int>((609.0 - 384.0) * m_screenScale) / 2;
    if (m_playerGUID == m_stickToGUID) {
        m_floatingDistance = static_cast<int>(m_floatingDistance * 1.5);
    }
}

bool worldText::Text::ended(const LARGE_INTEGER& now) const {
    return now.QuadPart - m_startTime.QuadPart > m_totalTime * getPerformanceCounterFrequency().QuadPart;
}

double worldText::Text::frames(const LARGE_INTEGER& now) const {
    return static_cast<double>((now.QuadPart - m_startTime.QuadPart) / m_timingPrecision.QuadPart);
}

double worldText::Text::seconds(const LARGE_INTEGER& now) const {
    return static_cast<double>(now.QuadPart - m_startTime.QuadPart) / getPerformanceCounterFrequency().QuadPart;
}

uint32_t worldText::Text::anchor(float selfHeightDivisor, C3Vector& screen) const {
    const uint32_t stickTo = vanilla1121_unitObject(m_stickToGUID);
    if (stickTo == 0) {
        return 0;
    }

    const C3Vector feet = vanilla1121_unitPosition(stickTo);
    C3Vector pos = feet;
    const float h = vanilla1121_unitCollisionBoxHeight(stickTo);
    if (m_stickToGUID != m_playerGUID) {
        pos.z += std::fmin(4.0f, h);
    }
    else {
        pos.z += h / selfHeightDivisor;
    }

    screen = vanilla1121_worldToScreen(pos);
    if (screen.x < 0.0f || screen.y < 0.0f) {
        return 0;
    }

    if (m_stickToGUID != m_playerGUID) {
        const C3Vector camPos = vanilla1121_getCameraPosition(vanilla1121_getCamera());
        const C3Vector playerPos = vanilla1121_unitPosition(vanilla1121_unitObject(m_playerGUID));
        screen.y -= static_cast<float>(m_nameplatesOffset * UnitXP_distanceBetween(camPos, playerPos) / UnitXP_distanceBetween(camPos, feet));
    }
    return stickTo;
}

void worldText::Text::place(const C3Vector& anchor, int dx, int dy) {
    const int x = static_cast<int>(anchor.x) + dx;
    const int y = static_cast<int>(anchor.y) + dy;
    SetRect(&m_rect, x - m_width / 2, y - m_height, x + m_width / 2, y);
}

void worldText::Text::drawWithShadow(ID3DXFont* font, DWORD format) {
    const int shadowWeight = 2;
    RECT shadow = m_rect;
    if (m_playerGUID == m_stickToGUID) {
        OffsetRect(&shadow, shadowWeight, shadowWeight);
    }
    else {
        OffsetRect(&shadow, 2 * shadowWeight, -shadowWeight);
    }
    font->DrawTextW(m_sprite, m_text.c_str(), -1, &shadow, format, D3DCOLOR_ARGB(static_cast<int>(200 * m_alpha), 0, 0, 0));
    font->DrawTextW(m_sprite, m_text.c_str(), -1, &m_rect, format, D3DCOLOR_ARGB(static_cast<int>(m_a * m_alpha), m_r, m_g, m_b));
}

void worldText::Text::drawIcon(double scale) {
    IDirect3DTexture9* texture = deviceTexture(m_icon.texture);
    D3DSURFACE_DESC desc = {};
    if (texture == NULL || FAILED(texture->GetLevelDesc(0, &desc)) || desc.Width == 0 || desc.Height == 0) {
        return;
    }
    const LONG insetX = static_cast<LONG>(desc.Width * m_icon.inset);
    const LONG insetY = static_cast<LONG>(desc.Height * m_icon.inset);
    const RECT source = { insetX, insetY, static_cast<LONG>(desc.Width) - insetX, static_cast<LONG>(desc.Height) - insetY };

    const float s = static_cast<float>(scale);
    const float size = static_cast<float>(m_height);
    const float cx = (m_rect.left + m_rect.right) / 2.0f;
    const float cy = (m_rect.top + m_rect.bottom) / 2.0f;
    const float left = cx + s * (m_rect.left - size * 1.25f - cx);
    const float top = cy + s * (m_rect.top - cy);

    D3DXMATRIX previous;
    m_sprite->GetTransform(&previous);
    const D3DMATRIX transform = scaleAndMove(s * size / (source.bottom - source.top), left, top);
    m_sprite->SetTransform(reinterpret_cast<const D3DXMATRIX*>(&transform));
    m_sprite->Draw(texture, &source, NULL, NULL, D3DCOLOR_ARGB(static_cast<int>(m_a * m_alpha), 255, 255, 255));
    m_sprite->SetTransform(&previous);
}

worldText::Floating::Floating(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, FLOATING_DIRECTION direction, ID3DXFont* font, ID3DXSprite* sprite, bool serif, Icon icon)
    : Text(std::move(text), stickToGUID, r, g, b, a, icon, 1.9, 1.3, font) {
    m_serif = serif;
    m_direction = direction;
    m_instanceCount++;
    m_arcTowardsRight = m_instanceCount % 2 == 0 ? 1 : -1;
    m_arcRadius = 150.0 * m_screenScale;

    update(font, sprite);
}

int worldText::Floating::update(ID3DXFont* font, ID3DXSprite* sprite) {
    m_font = font;
    m_sprite = sprite;

    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    if (ended(now)) {
        return -1;
    }

    C3Vector p = {};
    const uint32_t unit = anchor(5.0f, p);
    if (unit == 0) {
        return 0;
    }

    const double elapsed = frames(now);
    const double totalFrameCount = m_totalTime * animationFPS;
    const double step = elapsed / totalFrameCount;

    switch (m_direction) {
    case down:
        place(p, 0, static_cast<int>(step * m_floatingDistance));
        break;
    case arc:
        place(p, static_cast<int>(m_arcTowardsRight * (m_arcRadius * cos(M_PI_2 * step) - m_arcRadius)), -static_cast<int>(m_arcRadius * sin(M_PI_2 * step)));
        break;
    default:
        place(p, 0, -static_cast<int>(step * m_floatingDistance));
    }

    const double fadeOut = m_fadeOutTime * animationFPS;
    m_alpha = elapsed > fadeOut ? std::fmax(0.0, 1.0 - (elapsed - fadeOut) / (totalFrameCount - fadeOut)) : 1.0;

    // We test inSight so late that even the unit is out of sight, its m_rect get updated
    if (0 >= camera_inSight(unit)) {
        return 0;
    }

    return 1;
}

void worldText::Floating::draw() {
    drawWithShadow(m_font, DT_LEFT);
    drawIcon(1.0);
}

void worldText::Floating::fastForward(int ffDistance) {
    m_startTime.QuadPart -= static_cast<LONGLONG>((static_cast<double>(ffDistance) / static_cast<double>(m_floatingDistance)) * m_totalTime * animationFPS) * m_timingPrecision.QuadPart;
}

worldText::Crit::Crit(std::wstring text, uint64_t stickToGUID, int r, int g, int b, int a, Icon icon, const FontSet& fonts, ID3DXSprite* sprite)
    : Text(std::move(text), stickToGUID, r, g, b, a, icon, 2.2, 1.6, fonts.huge) {
    m_scale = 1.0;
    m_fontDraw = fonts.normal;
    m_drawFormat = DT_LEFT;
    m_pushEndX = 0;
    m_pushEndY = 0;
    m_pushStartTime = {};

    update(fonts, sprite);
}

int worldText::Crit::update(const FontSet& fonts, ID3DXSprite* sprite) {
    m_fonts = fonts;
    m_sprite = sprite;

    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    if (ended(now)) {
        return -1;
    }

    C3Vector screenPos = {};
    const uint32_t unit = anchor(2.0f, screenPos);
    if (unit == 0) {
        return 0;
    }

    int offsetX = 0;
    int offsetY = 0;
    if (wowStyleCrit) {
        popAnimation(seconds(now), offsetY);
    }
    else {
        classicAnimation(frames(now), offsetX, offsetY);
    }

    // Pushed aside over 0.3 seconds
    const double pushFrames = static_cast<double>((now.QuadPart - m_pushStartTime.QuadPart) / m_timingPrecision.QuadPart);
    const double push = std::fmin(1.0, pushFrames / (0.3 * animationFPS));
    place(screenPos, offsetX + static_cast<int>(push * m_pushEndX), offsetY + static_cast<int>(push * m_pushEndY));

    // We test inSight so late that even the unit is out of sight, its m_rect get updated
    if (0 >= camera_inSight(unit)) {
        return 0;
    }

    return 1;
}

// Fades in at the normal font's size over 0.2 seconds, shaking for 0.3, then holds at the big font's size and
// fades out
void worldText::Crit::classicAnimation(double frames, int& offsetX, int& offsetY) {
    m_scale = 1.0;
    if (frames < 0.2 * animationFPS) {
        m_fontDraw = m_fonts.normal;
        m_drawFormat = DT_CENTER | DT_VCENTER;
        m_alpha = frames / (0.2 * animationFPS);
        m_alpha = std::fmax(0.0, m_alpha);
        m_alpha = std::fmin(1.0, m_alpha);
    }
    else {
        m_fontDraw = m_fonts.big;
        m_drawFormat = DT_LEFT;

        double totalFrameCount = m_totalTime * animationFPS;
        double fadeOut = m_fadeOutTime * animationFPS;
        if (frames > fadeOut) {
            m_alpha = 1.0 - (frames - fadeOut) / (totalFrameCount - fadeOut);
            m_alpha = std::fmax(0.0, m_alpha);
            m_alpha = std::fmin(1.0, m_alpha);
        }
        else {
            m_alpha = 1.0;
        }
    }

    // shake
    double totalFrameCount = 0.3 * animationFPS;
    if (frames < totalFrameCount) {
        double shakePower = std::exp(-2.0 * frames / totalFrameCount);
        double waveX = std::cos(M_PI * 2.0 * frames / totalFrameCount);
        double waveY = std::sin(M_PI * 2.0 * frames / totalFrameCount * 3.0);
        double height = m_rect.bottom - m_rect.top;
        offsetX = static_cast<int>(shakePower * waveX * height / 6);
        offsetY = static_cast<int>(shakePower * waveY * height / 6);
    }
}

// Grows from the big font's size to critPeakScale while fading in, settles to critEndScale over 0.13 seconds, then
// floats up and fades out
void worldText::Crit::popAnimation(double seconds, int& offsetY) {
    const double popDownTime = 0.13;
    const double fadeInTime = 0.05;
    const double popEnd = critPopUpTime + popDownTime;

    m_fontDraw = m_fonts.huge;
    m_drawFormat = DT_CENTER | DT_VCENTER | DT_NOCLIP;

    if (seconds < critPopUpTime) {
        const double t = seconds / critPopUpTime;
        const double ease = 1.0 - (1.0 - t) * (1.0 - t);
        m_scale = 1.0 + (critPeakScale - 1.0) * ease;
    }
    else if (seconds < popEnd) {
        const double t = (seconds - critPopUpTime) / popDownTime;
        const double ease = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
        m_scale = critPeakScale - (critPeakScale - critEndScale) * ease;
    }
    else {
        m_scale = critEndScale;
    }

    if (seconds < fadeInTime) {
        m_alpha = seconds / fadeInTime;
    }
    else if (seconds > m_fadeOutTime) {
        m_alpha = 1.0 - (seconds - m_fadeOutTime) / (m_totalTime - m_fadeOutTime);
    }
    else {
        m_alpha = 1.0;
    }
    m_alpha = std::fmax(0.0, std::fmin(1.0, m_alpha));

    if (seconds > popEnd) {
        offsetY = -static_cast<int>(std::fmin(1.0, (seconds - popEnd) / (m_totalTime - popEnd)) * m_floatingDistance);
    }
}

void worldText::Crit::push(int toX, int toY) {
    m_pushEndX = toX;
    m_pushEndY = toY;
    QueryPerformanceCounter(&m_pushStartTime);
}

bool worldText::Crit::intersect(const RECT& rect) const {
    RECT overlap = {};
    return IntersectRect(&overlap, &m_rect, &rect) != 0;
}

void worldText::Crit::draw() {
    // A wow-style crit draws with the huge font, made at critEndScale, and scales around its centre for the rest
    const double drawScale = m_fontDraw == m_fonts.huge ? m_scale / critEndScale : m_scale;
    const bool scaled = std::fabs(drawScale - 1.0) > 0.001;
    D3DXMATRIX previous;
    if (scaled) {
        m_sprite->GetTransform(&previous);
        const float s = static_cast<float>(drawScale);
        const float cx = (m_rect.left + m_rect.right) / 2.0f;
        const float cy = (m_rect.top + m_rect.bottom) / 2.0f;
        const D3DMATRIX transform = scaleAndMove(s, cx - s * cx, cy - s * cy);
        m_sprite->SetTransform(reinterpret_cast<const D3DXMATRIX*>(&transform));
    }

    drawWithShadow(m_fontDraw, m_drawFormat);

    if (scaled) {
        m_sprite->SetTransform(&previous);
    }
    drawIcon(drawScale);
}

worldText::CritsGroup::CritsGroup(uint64_t stickToGUID, const FontSet& fonts, ID3DXSprite* sprite, bool serif) {
    m_stickToGUID = stickToGUID;
    m_fonts = fonts;
    m_sprite = sprite;
    m_serif = serif;

    RECT rectTemp = {};
    SetRect(&rectTemp, 0, 0, 1, 1);
    m_pushHeight = (wowStyleCrit ? fonts.huge : fonts.big)->DrawTextW(NULL, L"88888", -1, &rectTemp, DT_LEFT | DT_CALCRECT, D3DCOLOR_XRGB(200, 200, 200));
    m_pushWidth = rectTemp.right;
    // Room for a crit's icon, as wide as the crit is tall and a quarter of that apart from it
    if (spellIcons) {
        m_pushWidth += m_pushHeight * 5 / 4;
    }
}

int worldText::CritsGroup::update(const FontSet& fonts, ID3DXSprite* sprite) {
    m_fonts = fonts;
    m_sprite = sprite;

    bool end = true;
    for (std::optional<Placed>& slot : m_slots) {
        if (slot.has_value() == false) {
            continue;
        }
        const int result = slot->crit.update(m_fonts, m_sprite);
        if (result >= 0) {
            end = false;
            slot->visible = result == 1;
        }
        else {
            slot.reset();
        }
    }
    return end ? -1 : 1;
}

bool worldText::CritsGroup::intersect(const RECT& rect) const {
    for (const std::optional<Placed>& slot : m_slots) {
        if (slot.has_value() && slot->visible && slot->crit.intersect(rect)) {
            return true;
        }
    }
    return false;
}

void worldText::CritsGroup::draw() {
    for (std::optional<Placed>& slot : m_slots) {
        if (slot.has_value() && slot->visible) {
            slot->crit.draw();
        }
    }
}

// The new crit takes the centre. The one there moves to the first free place beside it, above it or below it, on a
// random side when both sides are free; with no place free, it ends.
void worldText::CritsGroup::add(std::wstring text, int r, int g, int b, int a, Icon icon) {
    Crit crit(std::move(text), m_stickToGUID, r, g, b, a, icon, m_fonts, m_sprite);

    if (m_slots[0].has_value()) {
        static const int rowOffsetY[] = { 0, -1, 1 };
        for (int row = 0; row < 3; ++row) {
            const int left = 1 + row * 2;
            const bool leftFree = m_slots[left].has_value() == false;
            const bool rightFree = m_slots[left + 1].has_value() == false;
            if (leftFree == false && rightFree == false) {
                continue;
            }
            const bool toLeft = leftFree && rightFree ? std::uniform_int_distribution{ 0, 1 }(rnd) == 0 : leftFree;
            std::optional<Placed>& to = m_slots[toLeft ? left : left + 1];
            to = std::move(m_slots[0]);
            to->crit.push(toLeft ? -m_pushWidth : m_pushWidth, rowOffsetY[row] * m_pushHeight);
            break;
        }
    }

    m_slots[0] = Placed{ std::move(crit), true };
}
