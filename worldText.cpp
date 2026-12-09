#define _USE_MATH_DEFINES
#include <cmath>
#include <random>

#include <Windows.h>

#include "worldText.h"
#include "Vanilla1121_functions.h"
#include "utf8_to_utf16.h"
#include "inSight.h"
#include "distanceBetween.h"

const int worldText::animationFPS = 180;
uint64_t worldText::Floating::m_instanceCount = 0;
double worldText::nameplateHeight = 55.0f;
bool worldText::wowStyleCrit = false;
double worldText::critPeakScale = 2.5;
double worldText::critEndScale = 1.3;
double worldText::critPopUpTime = 0.07;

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

// The Direct3D texture of a PvP rank's badge, 5 to 19: one of the 15 the client loads at world entry into
// s_rankBadgeTextures 0xce88dc for its honor text. GetTextureDeviceObject 0x44acf0 gives the texture's device
// texture, waiting for its file, and the Direct3D device's LoadTexture 0x5a0d70 creates and uploads the
// Direct3D texture, at +0x48, when the client has not drawn that badge yet. Null when there is none.
static IDirect3DTexture9* rankBadgeTexture(uint32_t rank) {
    if (rank < 5 || rank > 19) {
        return NULL;
    }
    void* texture = reinterpret_cast<void* const*>(0xce88dc)[rank - 5];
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

worldText::Floating::Floating(std::string text, uint64_t stickToGUID, int r, int g, int b, int a, FLOATING_DIRECTION direction, ID3DXFont* font, ID3DXSprite* sprite, bool serif, LPDIRECT3DDEVICE9 device, uint32_t rankBadge) {
    m_text = utf8_to_utf16(text);
    m_rankBadge = rankBadge;
    m_stickToGUID = stickToGUID;
    m_playerGUID = vanilla1121_playerGUID();
    m_serif = serif;
    m_r = r;
    m_g = g;
    m_b = b;
    m_a = a;
    m_alpha = 1.0;
    m_direction = direction;
    m_instanceCount++;
    m_arcTowardsRight = m_instanceCount % 2 == 0 ? 1 : -1;

    QueryPerformanceCounter(&m_startTime);

    SetRect(&m_rect, 0, 0, 1, 1);
    m_height = font->DrawTextW(NULL, m_text.c_str(), -1, &m_rect, DT_LEFT | DT_CALCRECT, D3DCOLOR_XRGB(r, g, b));
    m_width = m_rect.right;

    m_timingPrecision.QuadPart = getPerformanceCounterFrequency().QuadPart / animationFPS;
    m_totalTime = 1.9;
    m_fadeOutTime = 1.3;
    m_shadowWeight = 2;
    m_offsetY = 0;
    m_offsetX = 0;

    const float uiScale = interfaceScale();

    RECT winSize = vanilla1121_gameClientRect();

    m_arcRadius = 150.0 / 768.0 / uiScale * (winSize.bottom - winSize.top);
    m_nameplatesOffset = nameplateHeight / 768.0f / uiScale * (winSize.bottom - winSize.top);

    m_floatingDistance = static_cast<int>((609.0 - 384.0) / 768.0 / uiScale * (winSize.bottom - winSize.top));
    m_floatingDistance /= 2;
    if (m_playerGUID == m_stickToGUID) {
        m_floatingDistance = static_cast<int>(m_floatingDistance * 1.5);
    }

    update(font, sprite, device);
}

// The screen point a text over a unit hangs from: over the unit's head, capped at 4 yards, and lifted by
// the nameplate offset scaled by how much farther from the camera the unit is than the player; over the player,
// at 1/selfHeightDivisor of its height. False when the unit is gone or the point is off the screen.
static bool textAnchor(uint64_t stickToGUID, uint64_t playerGUID, double nameplatesOffset, float selfHeightDivisor, C3Vector& screen) {
    uint32_t stickTo = vanilla1121_unitObject(stickToGUID);
    if (stickTo == 0) {
        return false;
    }

    const C3Vector feet = vanilla1121_unitPosition(stickTo);
    C3Vector pos = feet;
    float h = vanilla1121_unitCollisionBoxHeight(stickTo);
    if (stickToGUID != playerGUID) {
        pos.z += std::fmin(4.0f, h);
    }
    else {
        pos.z += h / selfHeightDivisor;
    }

    screen = vanilla1121_worldToScreen(pos);
    if (screen.x < 0.0f || screen.y < 0.0f) {
        return false;
    }

    if (stickToGUID != playerGUID) {
        C3Vector camPos = vanilla1121_getCameraPosition(vanilla1121_getCamera());
        C3Vector playerPos = vanilla1121_unitPosition(vanilla1121_unitObject(playerGUID));
        screen.y -= static_cast<float>(nameplatesOffset * UnitXP_distanceBetween(camPos, playerPos) / UnitXP_distanceBetween(camPos, feet));
    }
    return true;
}

int worldText::Floating::update(ID3DXFont* font, ID3DXSprite* sprite, LPDIRECT3DDEVICE9 device) {
    m_font = font;
    m_device = device;
    m_sprite = sprite;

    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);

    if (now.QuadPart - m_startTime.QuadPart > m_totalTime * getPerformanceCounterFrequency().QuadPart) {
        return -1;
    }

    C3Vector p = {};
    if (textAnchor(m_stickToGUID, m_playerGUID, m_nameplatesOffset, 5.0f, p) == false) {
        return 0;
    }

    double elapsed = static_cast<double>((now.QuadPart - m_startTime.QuadPart) / m_timingPrecision.QuadPart);
    double totalFrameCount = m_totalTime * animationFPS;
    double step = elapsed / totalFrameCount;


    switch (m_direction) {
    case down:
    {
        SetRect(&m_rect, static_cast<int>(p.x) - m_width / 2 + m_offsetX, static_cast<int>(p.y) - m_height + m_offsetY + static_cast<int>(step * m_floatingDistance), static_cast<int>(p.x) + m_width / 2 + m_offsetX, static_cast<int>(p.y) + m_offsetY + static_cast<int>(step * m_floatingDistance));
        break;
    }
    case arc:
    {

        int arcX = static_cast<int>(m_arcTowardsRight * (m_arcRadius * cos(M_PI_2 * step) - m_arcRadius));
        int arcY = static_cast<int>(m_arcRadius * sin(M_PI_2 * step));

        SetRect(&m_rect, static_cast<int>(p.x) - m_width / 2 + m_offsetX + arcX, static_cast<int>(p.y) - m_height + m_offsetY - arcY, static_cast<int>(p.x) + m_width / 2 + m_offsetX + arcX, static_cast<int>(p.y) + m_offsetY - arcY);
        break;
    }
    default:
    {
        SetRect(&m_rect, static_cast<int>(p.x) - m_width / 2 + m_offsetX, static_cast<int>(p.y) - m_height + m_offsetY - static_cast<int>(step * m_floatingDistance), static_cast<int>(p.x) + m_width / 2 + m_offsetX, static_cast<int>(p.y) + m_offsetY - static_cast<int>(step * m_floatingDistance));
    }
    }

    double fadeOut = m_fadeOutTime * animationFPS;
    if (elapsed > fadeOut) {
        m_alpha = 1.0 - (elapsed - fadeOut) / (totalFrameCount - fadeOut);
        m_alpha = std::fmax(0.0, m_alpha);
    }
    else {
        m_alpha = 1.0;
    }

    // We test inSight so late that even the unit is out of sight, its m_rect get updated
    if (0 >= camera_inSight(vanilla1121_unitObject(m_stickToGUID))) {
        return 0;
    }

    return 1;
}

void worldText::Floating::draw() {
    RECT shadowRect = {};
    CopyRect(&shadowRect, &m_rect);
    shadowRect.left += m_shadowWeight;
    shadowRect.right += m_shadowWeight;

    if (m_playerGUID == m_stickToGUID) {
        shadowRect.top += m_shadowWeight;
        shadowRect.bottom += m_shadowWeight;
    }
    else {
        shadowRect.left += m_shadowWeight;
        shadowRect.right += m_shadowWeight;
        shadowRect.top -= m_shadowWeight;
        shadowRect.bottom -= m_shadowWeight;
    }

    m_font->DrawTextW(m_sprite, m_text.c_str(), -1, &shadowRect, DT_LEFT, D3DCOLOR_ARGB(static_cast<int>(200 * m_alpha), 0, 0, 0));
    m_font->DrawTextW(m_sprite, m_text.c_str(), -1, &m_rect, DT_LEFT, D3DCOLOR_ARGB(static_cast<int>(m_a * m_alpha), m_r, m_g, m_b));

    // The badge, as tall as the text and a quarter of that left of it
    IDirect3DTexture9* badge = rankBadgeTexture(m_rankBadge);
    D3DSURFACE_DESC desc = {};
    if (badge != NULL && SUCCEEDED(badge->GetLevelDesc(0, &desc)) && desc.Height > 0) {
        const float size = static_cast<float>(m_height);
        const float scale = size / desc.Height;
        D3DMATRIX transform = {};
        transform._11 = scale;
        transform._22 = scale;
        transform._33 = 1.0f;
        transform._44 = 1.0f;
        transform._41 = m_rect.left - size * 1.25f;
        transform._42 = static_cast<float>(m_rect.top);
        m_sprite->SetTransform(reinterpret_cast<const D3DXMATRIX*>(&transform));
        m_sprite->Draw(badge, NULL, NULL, NULL, D3DCOLOR_ARGB(static_cast<int>(m_a * m_alpha), 255, 255, 255));

        D3DMATRIX identity = {};
        identity._11 = identity._22 = identity._33 = identity._44 = 1.0f;
        m_sprite->SetTransform(reinterpret_cast<const D3DXMATRIX*>(&identity));
    }
}

void worldText::Floating::fastForward(int ffDistance) {
    m_startTime.QuadPart -= static_cast<LONGLONG>((static_cast<double>(ffDistance) / static_cast<double>(m_floatingDistance)) * m_totalTime * animationFPS) * m_timingPrecision.QuadPart;
}

worldText::Crit::Crit(std::string text, uint64_t stickToGUID, int r, int g, int b, int a, ID3DXFont* fontNormal, ID3DXFont* fontBig, ID3DXFont* fontHuge, ID3DXSprite* sprite, bool serif, LPDIRECT3DDEVICE9 device) {
    m_text = utf8_to_utf16(text);
    m_serif = serif;
    m_stickToGUID = stickToGUID;
    m_playerGUID = vanilla1121_playerGUID();
    m_totalTime = 2.2;
    m_fadeOutTime = 1.6;
    m_r = r;
    m_g = g;
    m_b = b;
    m_a = a;
    m_alpha = 1.0;
    m_scale = 1.0;
    m_timingPrecision.QuadPart = getPerformanceCounterFrequency().QuadPart / animationFPS;
    m_drawFormat = DT_LEFT;
    m_pushStartX = 0;
    m_pushStartY = 0;
    m_pushEndX = 0;
    m_pushEndY = 0;
    m_pushStartTime = {};

    QueryPerformanceCounter(&m_startTime);

    SetRect(&m_rect, 0, 0, 1, 1);
    m_height = fontHuge->DrawTextW(NULL, m_text.c_str(), -1, &m_rect, DT_LEFT | DT_CALCRECT, D3DCOLOR_XRGB(r, g, b));
    m_width = m_rect.right;

    m_shadowWeight = 2;
    m_fontDraw = fontNormal;

    const float uiScale = interfaceScale();

    RECT winSize = vanilla1121_gameClientRect();

    m_nameplatesOffset = nameplateHeight / 768.0f / uiScale * (winSize.bottom - winSize.top);

    // Original
    m_floatingDistance = static_cast<int>((609.0 - 384.0) / 768.0 / uiScale * (winSize.bottom - winSize.top));

    // Adjusted
    m_floatingDistance /= 2;
    if (m_playerGUID == m_stickToGUID) {
        m_floatingDistance = static_cast<int>(m_floatingDistance * 1.5);
    }

    update(fontNormal, fontBig, fontHuge, sprite, device);
}

int worldText::Crit::update(ID3DXFont* fontNormal, ID3DXFont* fontBig, ID3DXFont* fontHuge, ID3DXSprite* sprite, LPDIRECT3DDEVICE9 device) {
    m_fontNormal = fontNormal;
    m_fontBig = fontBig;
    m_fontHuge = fontHuge;
    m_device = device;
    m_sprite = sprite;

    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);

    if (now.QuadPart - m_startTime.QuadPart > m_totalTime * getPerformanceCounterFrequency().QuadPart) {
        return -1;
    }

    C3Vector screenPos = {};
    if (textAnchor(m_stickToGUID, m_playerGUID, m_nameplatesOffset, 2.0f, screenPos) == false) {
        return 0;
    }

    int offsetX = 0;
    int offsetY = 0;
    if (wowStyleCrit) {
        popAnimation(static_cast<double>(now.QuadPart - m_startTime.QuadPart) / getPerformanceCounterFrequency().QuadPart, offsetY);
    }
    else {
        classicAnimation(static_cast<double>((now.QuadPart - m_startTime.QuadPart) / m_timingPrecision.QuadPart), offsetX, offsetY);
    }

    // push animation
    double push = 0.0;
    {
        double elapsed = static_cast<double>((now.QuadPart - m_pushStartTime.QuadPart) / m_timingPrecision.QuadPart);
        double totalFrameCount = 0.3 * animationFPS;

        push = std::fmin(1.0, elapsed / totalFrameCount);
    }

    offsetX += static_cast<int>(push * (m_pushEndX - m_pushStartX));
    offsetY += static_cast<int>(push * (m_pushEndY - m_pushStartY));
    SetRect(&m_rect,
        static_cast<int>(screenPos.x) - m_width / 2 + offsetX,
        static_cast<int>(screenPos.y) - m_height + offsetY,
        static_cast<int>(screenPos.x) + m_width / 2 + offsetX,
        static_cast<int>(screenPos.y) + offsetY);

    // We test inSight so late that even the unit is out of sight, its m_rect get updated
    if (0 >= camera_inSight(vanilla1121_unitObject(m_stickToGUID))) {
        return 0;
    }

    return 1;
}

// Fades in at the normal font's size over 0.2 seconds, shaking for 0.3, then holds at the big font's size and
// fades out
void worldText::Crit::classicAnimation(double frames, int& offsetX, int& offsetY) {
    m_scale = 1.0;
    if (frames < 0.2 * animationFPS) {
        m_fontDraw = m_fontNormal;
        m_drawFormat = DT_CENTER | DT_VCENTER;
        m_alpha = frames / (0.2 * animationFPS);
        m_alpha = std::fmax(0.0, m_alpha);
        m_alpha = std::fmin(1.0, m_alpha);
    }
    else {
        m_fontDraw = m_fontBig;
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

    m_fontDraw = m_fontHuge;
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
    RECT tmp = {};
    if (IntersectRect(&tmp, &m_rect, &rect) != 0) {
        return true;
    }
    else {
        return false;
    }
}

void worldText::Crit::draw() {
    RECT shadowRect = {};
    CopyRect(&shadowRect, &m_rect);
    shadowRect.left += m_shadowWeight;
    shadowRect.right += m_shadowWeight;

    if (m_stickToGUID == m_playerGUID) {
        shadowRect.top += m_shadowWeight;
        shadowRect.bottom += m_shadowWeight;
    }
    else {
        shadowRect.left += m_shadowWeight;
        shadowRect.right += m_shadowWeight;
        shadowRect.top -= m_shadowWeight;
        shadowRect.bottom -= m_shadowWeight;
    }

    // A wow-style crit draws with the huge font, made at critEndScale, and scales around its centre for the rest
    const double drawScale = m_fontDraw == m_fontHuge ? m_scale / critEndScale : m_scale;
    const bool scaled = std::fabs(drawScale - 1.0) > 0.001;
    D3DXMATRIX previous;
    if (scaled) {
        m_sprite->GetTransform(&previous);
        const float s = static_cast<float>(drawScale);
        const float cx = (m_rect.left + m_rect.right) / 2.0f;
        const float cy = (m_rect.top + m_rect.bottom) / 2.0f;
        D3DMATRIX transform = {};
        transform._11 = s;
        transform._22 = s;
        transform._33 = 1.0f;
        transform._44 = 1.0f;
        transform._41 = cx - s * cx;
        transform._42 = cy - s * cy;
        m_sprite->SetTransform(reinterpret_cast<const D3DXMATRIX*>(&transform));
    }

    m_fontDraw->DrawTextW(m_sprite, m_text.c_str(), -1, &shadowRect, m_drawFormat, D3DCOLOR_ARGB(static_cast<int>(200 * m_alpha), 0, 0, 0));
    m_fontDraw->DrawTextW(m_sprite, m_text.c_str(), -1, &m_rect, m_drawFormat, D3DCOLOR_ARGB(static_cast<int>(m_a * m_alpha), m_r, m_g, m_b));

    if (scaled) {
        m_sprite->SetTransform(&previous);
    }
}

worldText::CritsGroup::CritsGroup(uint64_t stickToGUID, ID3DXFont* fontNormal, ID3DXFont* fontBig, ID3DXFont* fontHuge, ID3DXSprite* sprite, bool serif, LPDIRECT3DDEVICE9 device)
    : m_crits{} {
    m_stickToGUID = stickToGUID;
    m_fontBig = fontBig;
    m_fontHuge = fontHuge;
    m_fontNormal = fontNormal;
    m_device = device;
    m_sprite = sprite;
    m_serif = serif;

    RECT rectTemp = {};
    SetRect(&rectTemp, 0, 0, 1, 1);
    m_pushHeight = (wowStyleCrit ? fontHuge : fontBig)->DrawTextW(NULL, L"88888", -1, &rectTemp, DT_LEFT | DT_CALCRECT, D3DCOLOR_XRGB(200, 200, 200));
    m_pushWidth = rectTemp.right;
}

int worldText::CritsGroup::update(ID3DXFont* fontNormal, ID3DXFont* fontBig, ID3DXFont* fontHuge, ID3DXSprite* sprite, LPDIRECT3DDEVICE9 device) {
    m_fontBig = fontBig;
    m_fontHuge = fontHuge;
    m_fontNormal = fontNormal;
    m_device = device;
    m_sprite = sprite;

    bool end = true;
    for (auto it = m_crits.begin(); it != m_crits.end();) {
        int result = it->second.second.update(m_fontNormal, m_fontBig, m_fontHuge, m_sprite, m_device);
        if (result >= 0) {
            end = false;
            it->second.first = result;
            ++it;
        }
        else {
            it = m_crits.erase(it);
        }
    }

    if (end) {
        return -1;
    }
    else {
        return 1;
    }
}

bool worldText::CritsGroup::intersect(const RECT& rect) const {
    for (auto it = m_crits.begin(); it != m_crits.end(); ++it) {
        if (it->second.first == 1 && it->second.second.intersect(rect) == true) {
            return true;
        }
    }
    return false;
}

void worldText::CritsGroup::draw() {
    for (auto it = m_crits.begin(); it != m_crits.end(); ++it) {
        if (it->second.first == 1) {
            it->second.second.draw();
        }
    }
}

void worldText::CritsGroup::add(std::string text, int r, int g, int b, int a) {
    Crit newCrit(text, m_stickToGUID, r, g, b, a, m_fontNormal, m_fontBig, m_fontHuge, m_sprite, m_serif, m_device);

    if (m_crits.find("center") == m_crits.end()) {
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));
    }
    else if (m_crits.find("left") == m_crits.end() && m_crits.find("right") == m_crits.end()) {
        std::uniform_int_distribution dist{ 0,1 };
        if (dist(rnd) == 0) {
            m_crits.insert_or_assign("left", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("left")->second.second.push(-m_pushWidth, 0);
        }
        else {
            m_crits.insert_or_assign("right", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("right")->second.second.push(m_pushWidth, 0);
        }
    }
    else if (m_crits.find("left") == m_crits.end()) {
        m_crits.insert_or_assign("left", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("left")->second.second.push(-m_pushWidth, 0);
    }
    else if (m_crits.find("right") == m_crits.end()) {
        m_crits.insert_or_assign("right", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("right")->second.second.push(m_pushWidth, 0);
    }
    else if (m_crits.find("leftTop") == m_crits.end() && m_crits.find("rightTop") == m_crits.end()) {
        std::uniform_int_distribution dist{ 0,1 };
        if (dist(rnd) == 0) {
            m_crits.insert_or_assign("leftTop", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("leftTop")->second.second.push(-m_pushWidth, -m_pushHeight);
        }
        else {
            m_crits.insert_or_assign("rightTop", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("rightTop")->second.second.push(m_pushWidth, -m_pushHeight);
        }
    }
    else if (m_crits.find("leftTop") == m_crits.end()) {
        m_crits.insert_or_assign("leftTop", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("leftTop")->second.second.push(-m_pushWidth, -m_pushHeight);
    }
    else if (m_crits.find("rightTop") == m_crits.end()) {
        m_crits.insert_or_assign("rightTop", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("rightTop")->second.second.push(m_pushWidth, -m_pushHeight);
    }
    else if (m_crits.find("leftBottom") == m_crits.end() && m_crits.find("rightBottom") == m_crits.end()) {
        std::uniform_int_distribution dist{ 0,1 };
        if (dist(rnd) == 0) {
            m_crits.insert_or_assign("leftBottom", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("leftBottom")->second.second.push(-m_pushWidth, m_pushHeight);
        }
        else {
            m_crits.insert_or_assign("rightBottom", m_crits.find("center")->second);
            m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

            m_crits.find("rightBottom")->second.second.push(m_pushWidth, m_pushHeight);
        }
    }
    else if (m_crits.find("leftBottom") == m_crits.end()) {
        m_crits.insert_or_assign("leftBottom", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("leftBottom")->second.second.push(-m_pushWidth, m_pushHeight);
    }
    else if (m_crits.find("rightBottom") == m_crits.end()) {
        m_crits.insert_or_assign("rightBottom", m_crits.find("center")->second);
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));

        m_crits.find("rightBottom")->second.second.push(m_pushWidth, m_pushHeight);
    }
    else {
        m_crits.insert_or_assign("center", std::make_pair(1, newCrit));
    }
}
