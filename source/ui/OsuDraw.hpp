#pragma once

#include "core/OsuColour.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"

#include <SDL.h>
#include <string>
#include <vector>

namespace osu::ui {

namespace OsuDraw {

void fillRect(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c);
void drawRectOutline(SDL_Renderer* r, float x, float y, float w, float h, SDL_Color c);
void fillRoundedRect(SDL_Renderer* r, float x, float y, float w, float h, float radius, SDL_Color c);
void drawRoundedOutline(SDL_Renderer* r, float x, float y, float w, float h, float radius, SDL_Color c);
void fillShearedRect(SDL_Renderer* r, float x, float y, float w, float h, float shearPx, SDL_Color c);
void drawShearedOutline(SDL_Renderer* r, float x, float y, float w, float h, float shearPx, SDL_Color c);
void fillCircle(SDL_Renderer* r, float cx, float cy, float radius, SDL_Color c);
void drawCircleOutline(SDL_Renderer* r, float cx, float cy, float radius, float thickness, SDL_Color c);
void fillRingArc(SDL_Renderer* r, float cx, float cy, float outerR, float innerR, float startRad, float endRad, SDL_Color c);
void drawThickLine(SDL_Renderer* r, float x1, float y1, float x2, float y2, float thickness, SDL_Color c);

bool pointInRect(float px, float py, float x, float y, float w, float h);
bool pointInShearedRect(float px, float py, float x, float y, float w, float h, float shearPx);

void drawStarPill(SDL_Renderer* r, FontManager& fonts, float x, float y, double stars, float height = 24.0f);
void drawToggle(SDL_Renderer* r, float x, float y, float w, float h, bool value, SDL_Color accent);
void drawSlider(SDL_Renderer* r, float x, float y, float w, float h, float norm01, SDL_Color accent, bool focused);
void drawTextureCover(SDL_Renderer* r, SDL_Texture* tex, int dstW, int dstH, uint8_t dimAlpha);
void drawTextureTinted(SDL_Renderer* r, SDL_Texture* tex, SDL_Rect dst, SDL_Color tint);

void drawCursor(SDL_Renderer* r, const input::InputManager& input,
                SDL_Texture* cursorTex, SDL_Texture* trailTex, float scale);

} // namespace OsuDraw

class TrianglesBackground {
public:
    TrianglesBackground();
    void update(float dt, float speedMult = 1.0f);
    void render(SDL_Renderer* r, int w, int h, SDL_Color baseColor, uint8_t alpha = 42) const;

private:
    struct Tri {
        float x, y, size, speed, shade;
    };
    std::vector<Tri> m_tris;
};

class ToastManager {
public:
    void push(const std::string& title, const std::string& body, SDL_Color accent, float duration = 4.0f);
    void update(float dt);
    void render(SDL_Renderer* r, FontManager& fonts) const;

private:
    struct Toast {
        std::string title;
        std::string body;
        SDL_Color accent;
        float timer;
        float duration;
        float slide;
    };
    std::vector<Toast> m_toasts;
};

struct SharedAssets {
    SDL_Texture* logo = nullptr;
    SDL_Texture* menuBg1 = nullptr;
    SDL_Texture* menuBg2 = nullptr;
    SDL_Texture* cursor = nullptr;
    SDL_Texture* cursorTrail = nullptr;
    SDL_Texture* iconOsu = nullptr;
    SDL_Texture* iconMania = nullptr;
    SDL_Texture* iconAudio = nullptr;
    SDL_Texture* iconBeatmap = nullptr;
    SDL_Texture* iconClock = nullptr;
    SDL_Texture* iconRefresh = nullptr;
    SDL_Texture* iconLeft = nullptr;
    SDL_Texture* iconRight = nullptr;
    SDL_Texture* iconAdd = nullptr;
    SDL_Texture* iconCheck = nullptr;
    SDL_Texture* iconCross = nullptr;
    SDL_Texture* disc = nullptr;
    SDL_Texture* approachCircle = nullptr;
    SDL_Texture* ringGlow = nullptr;
    SDL_Texture* repeatEdge = nullptr;
    SDL_Texture* spinnerGlow = nullptr;

    void load(SDL_Renderer* r);
    void destroy();
};

} // namespace osu::ui
