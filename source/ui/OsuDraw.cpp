#include "ui/OsuDraw.hpp"
#include "core/Logger.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace osu::ui {

namespace OsuDraw {

static void restoreBlend(SDL_Renderer* r) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
}

void fillRect(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c) {
    if (c.a == 0 || w <= 0 || h <= 0) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)};
    SDL_RenderFillRect(r, &rc);
}

void drawRectOutline(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c) {
    if (c.a == 0 || w <= 0 || h <= 0) return;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rc{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)};
    SDL_RenderDrawRect(r, &rc);
}

void fillRoundedRect(SDL_Renderer* r, float x, float y, float w, float h, float radius, SDL_Color c) {
    if (c.a == 0 || w <= 1 || h <= 1) return;
    float rad = std::clamp(radius, 1.0f, std::min(w, h) * 0.5f);
    constexpr int kCornerSegs = 6;
    SDL_Vertex verts[12 + 4 * (kCornerSegs + 2)];
    int indices[18 + 4 * kCornerSegs * 3];
    int vIdx = 0;
    int iIdx = 0;

    auto addQuad = [&](float qx, float qy, float qw, float qh) {
        if (qw <= 0.0f || qh <= 0.0f) return;
        int base = vIdx;
        verts[vIdx++] = {{qx, qy}, c, {0, 0}};
        verts[vIdx++] = {{qx + qw, qy}, c, {0, 0}};
        verts[vIdx++] = {{qx + qw, qy + qh}, c, {0, 0}};
        verts[vIdx++] = {{qx, qy + qh}, c, {0, 0}};
        indices[iIdx++] = base; indices[iIdx++] = base + 1; indices[iIdx++] = base + 2;
        indices[iIdx++] = base; indices[iIdx++] = base + 2; indices[iIdx++] = base + 3;
    };

    // Center + left + right strips (non-overlapping)
    addQuad(x + rad, y, w - 2.0f * rad, h);
    addQuad(x, y + rad, rad, h - 2.0f * rad);
    addQuad(x + w - rad, y + rad, rad, h - 2.0f * rad);

    // 4 quarter-circle fans
    constexpr float kHalfPi = 1.57079632679f;
    const float cxArr[4] = {x + rad, x + w - rad, x + w - rad, x + rad};
    const float cyArr[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
    const float startArr[4] = {kHalfPi * 2.0f, kHalfPi * 3.0f, 0.0f, kHalfPi};
    for (int corner = 0; corner < 4; ++corner) {
        int center = vIdx;
        verts[vIdx++] = {{cxArr[corner], cyArr[corner]}, c, {0, 0}};
        for (int s = 0; s <= kCornerSegs; ++s) {
            float ang = startArr[corner] + (kHalfPi * s) / kCornerSegs;
            verts[vIdx++] = {{cxArr[corner] + std::cos(ang) * rad, cyArr[corner] + std::sin(ang) * rad}, c, {0, 0}};
        }
        for (int s = 0; s < kCornerSegs; ++s) {
            indices[iIdx++] = center;
            indices[iIdx++] = center + 1 + s;
            indices[iIdx++] = center + 2 + s;
        }
    }

    restoreBlend(r);
    SDL_RenderGeometry(r, nullptr, verts, vIdx, indices, iIdx);
}

void drawRoundedOutline(SDL_Renderer* r, float x, float y, float w, float h, float radius, SDL_Color c) {
    if (c.a == 0 || w <= 1 || h <= 1) return;
    float rad = std::clamp(radius, 1.0f, std::min(w, h) * 0.5f);
    constexpr int kCornerSegs = 5;
    SDL_FPoint pts[4 * (kCornerSegs + 1) + 1];
    int n = 0;
    constexpr float kHalfPi = 1.57079632679f;
    const float cxArr[4] = {x + rad, x + w - rad, x + w - rad, x + rad};
    const float cyArr[4] = {y + rad, y + rad, y + h - rad, y + h - rad};
    const float startArr[4] = {kHalfPi * 2.0f, kHalfPi * 3.0f, 0.0f, kHalfPi};
    for (int corner = 0; corner < 4; ++corner) {
        for (int s = 0; s <= kCornerSegs; ++s) {
            float ang = startArr[corner] + (kHalfPi * s) / kCornerSegs;
            pts[n++] = {cxArr[corner] + std::cos(ang) * rad, cyArr[corner] + std::sin(ang) * rad};
        }
    }
    pts[n++] = pts[0];
    restoreBlend(r);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLinesF(r, pts, n);
}

void fillShearedRect(SDL_Renderer* r, float x, float y, float w, float h, float shearPx, SDL_Color c) {
    if (c.a == 0 || w <= 0 || h <= 0) return;
    SDL_Vertex verts[4] = {
        {{x + shearPx, y}, c, {0, 0}},
        {{x + w + shearPx, y}, c, {0, 0}},
        {{x + w, y + h}, c, {0, 0}},
        {{x, y + h}, c, {0, 0}}
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    restoreBlend(r);
    SDL_RenderGeometry(r, nullptr, verts, 4, idx, 6);
}

void drawShearedOutline(SDL_Renderer* r, float x, float y, float w, float h, float shearPx, SDL_Color c) {
    if (c.a == 0 || w <= 0 || h <= 0) return;
    SDL_FPoint pts[5] = {
        {x + shearPx, y},
        {x + w + shearPx, y},
        {x + w, y + h},
        {x, y + h},
        {x + shearPx, y}
    };
    restoreBlend(r);
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLinesF(r, pts, 5);
}

void fillCircle(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color c) {
    if (c.a == 0 || radius <= 0.5f) return;
    constexpr int kSegs = 20;
    SDL_Vertex verts[kSegs + 2];
    int idx[kSegs * 3];
    verts[0] = {{cx, cy}, c, {0, 0}};
    for (int i = 0; i <= kSegs; ++i) {
        float ang = (6.28318530718f * i) / kSegs;
        verts[i + 1] = {{cx + std::cos(ang) * radius, cy + std::sin(ang) * radius}, c, {0, 0}};
    }
    for (int i = 0; i < kSegs; ++i) {
        idx[i * 3 + 0] = 0;
        idx[i * 3 + 1] = i + 1;
        idx[i * 3 + 2] = i + 2;
    }
    restoreBlend(r);
    SDL_RenderGeometry(r, nullptr, verts, kSegs + 2, idx, kSegs * 3);
}

void drawCircleOutline(SDL_Renderer* r, float cx, float cy, float radius, float thickness, SDL_Color c) {
    if (c.a == 0 || radius <= 0.5f) return;
    float inner = std::max(0.5f, radius - thickness);
    fillRingArc(r, cx, cy, radius, inner, 0.0f, 6.28318530718f, c);
}

void fillRingArc(SDL_Renderer* r, float cx, float cy, float outerR, float innerR, float startRad, float endRad, SDL_Color c) {
    if (c.a == 0 || endRad <= startRad) return;
    constexpr int kSegs = 28;
    SDL_Color col = c;
    std::vector<SDL_Vertex> verts;
    std::vector<int> indices;
    verts.reserve((kSegs + 1) * 2);
    indices.reserve(kSegs * 6);

    for (int i = 0; i <= kSegs; ++i) {
        float a = startRad + (endRad - startRad) * (static_cast<float>(i) / kSegs);
        float cs = std::cos(a);
        float sn = std::sin(a);
        verts.push_back({{cx + cs * outerR, cy + sn * outerR}, col, {0, 0}});
        verts.push_back({{cx + cs * innerR, cy + sn * innerR}, col, {0, 0}});
    }
    for (int i = 0; i < kSegs; ++i) {
        int b = i * 2;
        indices.push_back(b);
        indices.push_back(b + 1);
        indices.push_back(b + 2);
        indices.push_back(b + 1);
        indices.push_back(b + 3);
        indices.push_back(b + 2);
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, verts.data(), static_cast<int>(verts.size()),
                       indices.data(), static_cast<int>(indices.size()));
}

void drawThickLine(SDL_Renderer* r, float x1, float y1, float x2, float y2, float thickness, SDL_Color c) {
    if (c.a == 0) return;
    float dx = x2 - x1;
    float dy = y2 - y1;
    float len = std::hypot(dx, dy);
    if (len < 0.01f) {
        fillCircle(r, x1, y1, thickness * 0.5f, c);
        return;
    }
    float nx = (-dy / len) * (thickness * 0.5f);
    float ny = (dx / len) * (thickness * 0.5f);
    SDL_Vertex verts[4] = {
        {{x1 + nx, y1 + ny}, c, {0, 0}},
        {{x2 + nx, y2 + ny}, c, {0, 0}},
        {{x2 - nx, y2 - ny}, c, {0, 0}},
        {{x1 - nx, y1 - ny}, c, {0, 0}}
    };
    const int idx[6] = {0, 1, 2, 0, 2, 3};
    restoreBlend(r);
    SDL_RenderGeometry(r, nullptr, verts, 4, idx, 6);
}

bool pointInRect(float px, float py, float x, float y, float w, float h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

bool pointInShearedRect(float px, float py, float x, float y, float w, float h, float shearPx) {
    if (py < y || py > y + h) return false;
    float t = (h > 0.0f) ? (py - y) / h : 0.0f;
    float left = x + shearPx * (1.0f - t);
    return px >= left && px <= left + w;
}

void drawStarPill(SDL_Renderer* r, FontManager& fonts, float x, float y, double stars, float height) {
    SDL_Color bg = core::OsuColour::forStarDifficulty(stars);
    SDL_Color fg = core::OsuColour::forStarDifficultyText(stars);
    char buf[24];
    snprintf(buf, sizeof(buf), "★ %.2f", stars);
    float w = std::max(64.0f, static_cast<float>(fonts.measureWidth(buf, FontSize::Small, true)) + 18.0f);
    fillRoundedRect(r, x, y, w, height, height * 0.5f, bg);
    if (stars >= 6.5) {
        drawRoundedOutline(r, x, y, w, height, height * 0.5f, core::OsuColour::withAlpha(fg, 180));
    }
    fonts.drawTextCentered(buf, x + w * 0.5f, y + height * 0.5f, FontSize::Small, fg, true);
}

void drawToggle(SDL_Renderer* r, float x, float y, float w, float h, bool value, SDL_Color accent) {
    SDL_Color track = value ? accent : core::OsuColour::fromHex(0x3a3240);
    fillRoundedRect(r, x, y, w, h, h * 0.5f, track);
    float knobR = h * 0.36f;
    float knobX = value ? (x + w - h * 0.5f) : (x + h * 0.5f);
    fillCircle(r, knobX, y + h * 0.5f, knobR, core::OsuColour::white());
}

void drawSlider(SDL_Renderer* r, float x, float y, float w, float h, float norm01, SDL_Color accent, bool focused) {
    norm01 = std::clamp(norm01, 0.0f, 1.0f);
    float trackH = 6.0f;
    float ty = y + (h - trackH) * 0.5f;
    fillRoundedRect(r, x, ty, w, trackH, 3.0f, core::OsuColour::fromHex(0x383242));
    if (norm01 > 0.01f) {
        fillRoundedRect(r, x, ty, w * norm01, trackH, 3.0f, accent);
    }
    float kx = x + w * norm01;
    float kr = focused ? 10.0f : 8.0f;
    fillCircle(r, kx, y + h * 0.5f, kr + (focused ? 3.0f : 0.0f), core::OsuColour::withAlpha(accent, focused ? 120 : 0));
    fillCircle(r, kx, y + h * 0.5f, kr, core::OsuColour::white());
}

void drawTextureCover(SDL_Renderer* r, SDL_Texture* tex, int dstW, int dstH, uint8_t dimAlpha) {
    if (!tex) {
        fillRect(r, 0, 0, static_cast<float>(dstW), static_cast<float>(dstH), core::OsuColour::fromHex(0x18131d));
        return;
    }
    int tw = 0, th = 0;
    SDL_QueryTexture(tex, nullptr, nullptr, &tw, &th);
    if (tw <= 0 || th <= 0) return;
    float scale = std::max(static_cast<float>(dstW) / tw, static_cast<float>(dstH) / th);
    int rw = static_cast<int>(tw * scale);
    int rh = static_cast<int>(th * scale);
    SDL_Rect dst{(dstW - rw) / 2, (dstH - rh) / 2, rw, rh};
    SDL_RenderCopy(r, tex, nullptr, &dst);
    if (dimAlpha > 0) {
        fillRect(r, 0, 0, static_cast<float>(dstW), static_cast<float>(dstH), {12, 10, 16, dimAlpha});
    }
}

void drawTextureTinted(SDL_Renderer* r, SDL_Texture* tex, SDL_Rect dst, SDL_Color tint) {
    if (!tex) return;
    SDL_SetTextureColorMod(tex, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(tex, tint.a);
    SDL_RenderCopy(r, tex, nullptr, &dst);
    SDL_SetTextureColorMod(tex, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex, 255);
}

void drawCursor(SDL_Renderer* r, const input::InputManager& input,
                SDL_Texture* cursorTex, SDL_Texture* trailTex, float scale) {
    // R3 Recenter ripple ring at screen center
    float flash = input.recenterFlash();
    if (flash > 0.0f) {
        float p = 1.0f - (flash / 0.45f);
        float rad = 18.0f + p * 110.0f;
        uint8_t a = static_cast<uint8_t>(220 * (1.0f - p));
        drawCircleOutline(r, 640.0f, 360.0f, rad, 4.0f, core::OsuColour::withAlpha(core::OsuColour::blue(), a));
        drawCircleOutline(r, 640.0f, 360.0f, rad * 0.65f, 2.0f, core::OsuColour::withAlpha(core::OsuColour::pink(), a));
    }

    // Cursor trail
    const auto& trail = input.trail();
    int trailSz = static_cast<int>(18.0f * scale);
    for (int i = 0; i < input::InputManager::kTrailSize; ++i) {
        const auto& tp = trail[i];
        if (tp.age >= 0.98f) continue;
        uint8_t a = static_cast<uint8_t>((1.0f - tp.age) * 140.0f);
        if (trailTex) {
            SDL_Rect dst{static_cast<int>(tp.x - trailSz * 0.5f), static_cast<int>(tp.y - trailSz * 0.5f), trailSz, trailSz};
            drawTextureTinted(r, trailTex, dst, core::OsuColour::withAlpha(core::OsuColour::pink(), a));
        } else {
            fillCircle(r, tp.x, tp.y, 6.0f * scale * (1.0f - tp.age), core::OsuColour::withAlpha(core::OsuColour::pink(), a));
        }
    }

    // Main cursor
    float cx = input.cursorX();
    float cy = input.cursorY();
    int sz = static_cast<int>(38.0f * scale);
    if (cursorTex) {
        SDL_Rect dst{static_cast<int>(cx - sz * 0.5f), static_cast<int>(cy - sz * 0.5f), sz, sz};
        SDL_RenderCopy(r, cursorTex, nullptr, &dst);
    } else {
        fillCircle(r, cx, cy, 12.0f * scale, core::OsuColour::pink());
        drawCircleOutline(r, cx, cy, 14.0f * scale, 2.0f, core::OsuColour::white());
    }
}

} // namespace OsuDraw

TrianglesBackground::TrianglesBackground() {
    m_tris.reserve(32);
    for (int i = 0; i < 32; ++i) {
        Tri t;
        t.x = static_cast<float>(std::rand() % 1360) - 40.0f;
        t.y = static_cast<float>(std::rand() % 820);
        t.size = 45.0f + static_cast<float>(std::rand() % 130);
        t.speed = 18.0f + static_cast<float>(std::rand() % 48);
        t.shade = 0.65f + static_cast<float>(std::rand() % 40) / 100.0f;
        m_tris.push_back(t);
    }
}

void TrianglesBackground::update(float dt, float speedMult) {
    for (auto& t : m_tris) {
        t.y -= t.speed * speedMult * dt;
        if (t.y + t.size < -20.0f) {
            t.y = 760.0f + t.size * 0.5f;
            t.x = static_cast<float>(std::rand() % 1360) - 40.0f;
        }
    }
}

void TrianglesBackground::render(SDL_Renderer* r, int /*w*/, int /*h*/, SDL_Color baseColor, uint8_t alpha) const {
    if (m_tris.empty() || alpha == 0) return;
    std::vector<SDL_Vertex> verts;
    verts.reserve(m_tris.size() * 3);
    for (const auto& t : m_tris) {
        float half = t.size * 0.5f;
        SDL_Color tc{
            static_cast<uint8_t>(std::clamp(baseColor.r * t.shade, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(baseColor.g * t.shade, 0.0f, 255.0f)),
            static_cast<uint8_t>(std::clamp(baseColor.b * t.shade, 0.0f, 255.0f)),
            alpha
        };
        verts.push_back({{t.x, t.y - t.size * 0.48f}, tc, {0, 0}});
        verts.push_back({{t.x - half, t.y + t.size * 0.42f}, tc, {0, 0}});
        verts.push_back({{t.x + half, t.y + t.size * 0.42f}, tc, {0, 0}});
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(r, nullptr, verts.data(), static_cast<int>(verts.size()), nullptr, 0);
}

void ToastManager::push(const std::string& title, const std::string& body, SDL_Color accent, float duration) {
    m_toasts.push_back({title, body, accent, 0.0f, duration, 0.0f});
    if (m_toasts.size() > 4) m_toasts.erase(m_toasts.begin());
}

void ToastManager::update(float dt) {
    for (auto& t : m_toasts) {
        t.timer += dt;
        float target = (t.timer < t.duration - 0.35f) ? 1.0f : 0.0f;
        t.slide += (target - t.slide) * std::min(1.0f, dt * 12.0f);
    }
    m_toasts.erase(std::remove_if(m_toasts.begin(), m_toasts.end(),
                                  [](const Toast& t) { return t.timer >= t.duration; }),
                   m_toasts.end());
}

void ToastManager::render(SDL_Renderer* r, FontManager& fonts) const {
    float y = 58.0f;
    for (const auto& t : m_toasts) {
        float w = 340.0f;
        float h = 62.0f;
        float x = 1280.0f - (w + 16.0f) * t.slide;
        OsuDraw::fillRoundedRect(r, x, y, w, h, 8.0f, {24, 20, 32, 238});
        OsuDraw::fillRect(r, x, y + 6.0f, 5.0f, h - 12.0f, t.accent);
        fonts.drawTextClipped(t.title, x + 16.0f, y + 10.0f, w - 26.0f, FontSize::Small, core::OsuColour::white(), true);
        fonts.drawTextClipped(t.body, x + 16.0f, y + 32.0f, w - 26.0f, FontSize::Small, core::OsuColour::gray(0.82f), false);
        y += h + 10.0f;
    }
}

static SDL_Texture* loadTex(SDL_Renderer* r, const char* path) {
    SDL_Texture* t = IMG_LoadTexture(r, path);
    if (!t) {
        core::Logger::warn("Failed to load texture %s: %s", path, IMG_GetError());
    } else {
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    return t;
}

void SharedAssets::load(SDL_Renderer* r) {
    logo           = loadTex(r, "romfs:/textures/logo.png");
    menuBg1        = loadTex(r, "romfs:/textures/menu-background-1.jpg");
    menuBg2        = loadTex(r, "romfs:/textures/menu-background-2.jpg");
    cursor         = loadTex(r, "romfs:/textures/menu-cursor.png");
    cursorTrail    = loadTex(r, "romfs:/textures/cursortrail.png");
    iconOsu        = loadTex(r, "romfs:/textures/icons/RulesetOsu.png");
    iconMania      = loadTex(r, "romfs:/textures/icons/RulesetMania.png");
    iconAudio      = loadTex(r, "romfs:/textures/icons/audio.png");
    iconBeatmap    = loadTex(r, "romfs:/textures/icons/beatmap.png");
    iconClock      = loadTex(r, "romfs:/textures/icons/clock.png");
    iconRefresh    = loadTex(r, "romfs:/textures/icons/arrow-cycle.png");
    iconLeft       = loadTex(r, "romfs:/textures/icons/LeftCircle.png");
    iconRight      = loadTex(r, "romfs:/textures/icons/RightCircle.png");
    iconAdd        = loadTex(r, "romfs:/textures/icons/add.png");
    iconCheck      = loadTex(r, "romfs:/textures/icons/check-circle.png");
    iconCross      = loadTex(r, "romfs:/textures/icons/cross-circle.png");
    disc           = loadTex(r, "romfs:/textures/gameplay/disc.png");
    approachCircle = loadTex(r, "romfs:/textures/gameplay/approachcircle.png");
    ringGlow       = loadTex(r, "romfs:/textures/gameplay/ring-glow.png");
    repeatEdge     = loadTex(r, "romfs:/textures/gameplay/repeat-edge-piece.png");
    spinnerGlow    = loadTex(r, "romfs:/textures/gameplay/spinner-glow.png");
    core::Logger::info("SharedAssets loaded.");
}

void SharedAssets::destroy() {
    auto kill = [](SDL_Texture*& t) { if (t) { SDL_DestroyTexture(t); t = nullptr; } };
    kill(logo); kill(menuBg1); kill(menuBg2); kill(cursor); kill(cursorTrail);
    kill(iconOsu); kill(iconMania); kill(iconAudio); kill(iconBeatmap); kill(iconClock);
    kill(iconRefresh); kill(iconLeft); kill(iconRight); kill(iconAdd); kill(iconCheck); kill(iconCross);
    kill(disc); kill(approachCircle); kill(ringGlow); kill(repeatEdge); kill(spinnerGlow);
}

} // namespace osu::ui
