#include "ui/MainMenuScreen.hpp"
#include "core/Localization.hpp"
#include "core/OsuColour.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace osu::ui {

namespace {
struct MenuBtnDef {
    const char* labelEs;
    const char* labelEn;
    uint32_t hex;
    MainMenuAction action;
};

constexpr MenuBtnDef kMenuButtons[4] = {
    {"JUGAR",       "PLAY",      0xea4488, MainMenuAction::Play},
    {"IMPORTAR SD", "IMPORT SD", 0x3b8ed6, MainMenuAction::ImportSd},
    {"OPCIONES",    "OPTIONS",   0x7e5bef, MainMenuAction::OpenSettings},
    {"SALIR",       "EXIT",      0x4e4359, MainMenuAction::Exit},
};
} // namespace

void MainMenuScreen::onEnter() {
    m_expanded = false;
    m_expandAnim = 0.0f;
}

MainMenuAction MainMenuScreen::update(float dt, const input::InputManager& input, audio::AudioEngine& audio, bool blockedByOverlay) {
    m_beatTime += dt;
    float beatPulse = 1.0f + 0.032f * std::pow(std::max(0.0f, std::sin(m_beatTime * 6.0f)), 4.0f);
    m_logoScale += (beatPulse - m_logoScale) * std::min(1.0f, dt * 12.0f);

    float targetExpand = m_expanded ? 1.0f : 0.0f;
    m_expandAnim += (targetExpand - m_expandAnim) * std::min(1.0f, dt * 10.0f);

    if (blockedByOverlay) return MainMenuAction::None;

    float logoCx = 640.0f - 280.0f * m_expandAnim;
    float logoCy = 372.0f;
    float logoR = 148.0f * (1.0f - 0.16f * m_expandAnim);

    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool tap = input.uiConfirmClick();
    bool hoverLogo = std::hypot(px - logoCx, py - logoCy) <= logoR + 18.0f;

    if (!m_expanded) {
        if ((input.buttonsDown() & HidNpadButton_A) || (tap && hoverLogo) || (tap && py > 50.0f)) {
            m_expanded = true;
            m_selectedBtn = 0;
            audio.playSfx(audio::Sfx::LogoSelect);
        }
        if (input.buttonsDown() & HidNpadButton_B) {
            m_expanded = true;
            m_selectedBtn = 3;
            audio.playSfx(audio::Sfx::LogoSelect);
        }
        return MainMenuAction::None;
    }

    // Expanded ButtonSystem navigation (D-Pad / Left Stick)
    uint64_t nav = input.navDown();
    if (nav & HidNpadButton_Right) {
        m_selectedBtn = (m_selectedBtn + 1) % 4;
        audio.playSfx(audio::Sfx::MenuHover);
    } else if (nav & HidNpadButton_Left) {
        m_selectedBtn = (m_selectedBtn + 3) % 4;
        audio.playSfx(audio::Sfx::MenuHover);
    }

    if (input.buttonsDown() & HidNpadButton_B) {
        m_expanded = false;
        audio.playSfx(audio::Sfx::MenuBack);
        return MainMenuAction::None;
    }

    // Button hit rects
    float barStartX = 480.0f;
    float barY = 318.0f;
    float btnW = 166.0f;
    float btnH = 108.0f;
    float gap = 10.0f;

    for (int i = 0; i < 4; ++i) {
        float bx = barStartX + i * (btnW + gap);
        if (OsuDraw::pointInShearedRect(px, py, bx, barY, btnW, btnH, 24.0f)) {
            if (input.pointerMoved() && m_selectedBtn != i) {
                m_selectedBtn = i;
                audio.playSfx(audio::Sfx::MenuHover);
            }
            if (tap) {
                m_selectedBtn = i;
                audio.playSfx(i == 0 ? audio::Sfx::MenuPlay : audio::Sfx::MenuSelect);
                return kMenuButtons[i].action;
            }
        }
    }

    if (tap && hoverLogo) {
        audio.playSfx(audio::Sfx::MenuPlay);
        return MainMenuAction::Play;
    }

    if (input.buttonsDown() & HidNpadButton_A) {
        audio.playSfx(m_selectedBtn == 0 ? audio::Sfx::MenuPlay : audio::Sfx::MenuSelect);
        return kMenuButtons[m_selectedBtn].action;
    }

    return MainMenuAction::None;
}

void MainMenuScreen::render(SDL_Renderer* r,
                            FontManager& fonts,
                            const SharedAssets& assets,
                            const TrianglesBackground& triangles,
                            const input::InputManager& /*input*/,
                            size_t totalMaps,
                            bool gyroEnabled,
                            float gyroSens) {
    // Parallax wallpaper + official rising triangles
    OsuDraw::drawTextureCover(r, assets.menuBg1 ? assets.menuBg1 : assets.menuBg2, 1280, 720, 120);
    triangles.render(r, 1280, 720, core::OsuColour::pink(), 34);

    // Subtle dark vignette at bottom
    OsuDraw::fillRect(r, 0, 620.0f, 1280.0f, 100.0f, {12, 10, 18, 175});

    // Horizontal ButtonSystem backdrop bar behind expanded buttons
    if (m_expandAnim > 0.02f) {
        float barH = 108.0f * m_expandAnim;
        float barY = 372.0f - barH * 0.5f;
        OsuDraw::fillRect(r, 0, barY, 1280.0f, barH, {20, 16, 28, static_cast<uint8_t>(220 * m_expandAnim)});

        float barStartX = 480.0f + (1.0f - m_expandAnim) * 260.0f;
        float btnW = 166.0f;
        float btnH = 108.0f;
        float gap = 10.0f;

        for (int i = 0; i < 4; ++i) {
            float bx = barStartX + i * (btnW + gap);
            bool sel = (i == m_selectedBtn);
            SDL_Color c = core::OsuColour::fromHex(kMenuButtons[i].hex, static_cast<uint8_t>(245 * m_expandAnim));
            if (sel) {
                c = core::OsuColour::lerp(c, core::OsuColour::white(), 0.16f);
            }
            OsuDraw::fillShearedRect(r, bx, 318.0f, btnW, btnH, 24.0f, c);
            if (sel) {
                OsuDraw::drawShearedOutline(r, bx - 2.0f, 316.0f, btnW + 4.0f, btnH + 4.0f, 24.0f,
                                            core::OsuColour::withAlpha(core::OsuColour::white(), static_cast<uint8_t>(240 * m_expandAnim)));
            }
            fonts.drawTextCentered(core::L(kMenuButtons[i].labelEs, kMenuButtons[i].labelEn), bx + btnW * 0.5f + 12.0f, 372.0f,
                                   FontSize::Small, core::OsuColour::withAlpha(core::OsuColour::white(), static_cast<uint8_t>(255 * m_expandAnim)), true);
        }
    }

    // Central pulsing official osu! logo
    float logoCx = 640.0f - 280.0f * m_expandAnim;
    float logoCy = 372.0f;
    float baseR = 168.0f * (1.0f - 0.16f * m_expandAnim) * m_logoScale;

    // Animated outer visualizer rings
    float ringAlpha = 0.25f + 0.15f * std::sin(m_beatTime * 4.0f);
    OsuDraw::drawCircleOutline(r, logoCx, logoCy, baseR + 22.0f, 3.0f,
                               core::OsuColour::withAlpha(core::OsuColour::pinkLight(), static_cast<uint8_t>(255 * ringAlpha)));
    OsuDraw::drawCircleOutline(r, logoCx, logoCy, baseR + 42.0f, 2.0f,
                               core::OsuColour::withAlpha(core::OsuColour::white(), static_cast<uint8_t>(90 * ringAlpha)));

    if (assets.logo) {
        int sz = static_cast<int>(baseR * 2.15f);
        SDL_Rect dst{static_cast<int>(logoCx - sz * 0.5f), static_cast<int>(logoCy - sz * 0.5f), sz, sz};
        SDL_RenderCopy(r, assets.logo, nullptr, &dst);
    } else {
        OsuDraw::fillCircle(r, logoCx, logoCy, baseR, core::OsuColour::pink());
        OsuDraw::drawCircleOutline(r, logoCx, logoCy, baseR, 8.0f, core::OsuColour::white());
        fonts.drawTextCentered("osu!", logoCx, logoCy, FontSize::Display, core::OsuColour::white(), true);
    }

    if (!m_expanded) {
        float promptAlpha = 0.65f + 0.35f * std::sin(m_beatTime * 3.5f);
        fonts.drawTextCentered(core::L("Pulsa [A] o toca el logo para comenzar",
                                       "Press [A] or tap the logo to start"),
                               640.0f, 592.0f, FontSize::Medium,
                               core::OsuColour::withAlpha(core::OsuColour::white(), static_cast<uint8_t>(255 * promptAlpha)), true);
    }

    // Footer status strip
    char info[160];
    snprintf(info, sizeof(info), core::L("Mapas: %zu  |  Inbox: sdmc:/osumaps  |  Giro: %s (%.1fx)  |  [R3] Recentrar  |  [-] Opciones  |  [+] Salir",
                                         "Maps: %zu  |  Inbox: sdmc:/osumaps  |  Gyro: %s (%.1fx)  |  [R3] Recenter  |  [-] Options  |  [+] Exit"),
             totalMaps, gyroEnabled ? "ON" : "OFF", gyroSens);
    fonts.drawTextCentered(info, 640.0f, 678.0f, FontSize::Small, core::OsuColour::gray(0.84f), false);
    fonts.drawTextCentered("osu!lazer NX  •  Standard + Mania  •  by noesio582", 640.0f, 646.0f, FontSize::Small, core::OsuColour::pinkLight(), true);
}

} // namespace osu::ui
