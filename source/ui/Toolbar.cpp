#include "ui/Toolbar.hpp"
#include "core/Localization.hpp"
#include "core/OsuColour.hpp"

#include <cstdio>
#include <ctime>

namespace osu::ui {

ToolbarAction Toolbar::updateAndRender(SDL_Renderer* r,
                                       FontManager& fonts,
                                       const SharedAssets& assets,
                                       const input::InputManager& input,
                                       beatmap::ModeFilter activeMode,
                                       bool settingsOpen,
                                       bool musicPlaying,
                                       const std::string& nowPlayingTitle,
                                       bool showFps,
                                       float fps) {
    // Official osu!lazer translucent dark top bar (44px)
    OsuDraw::fillRect(r, 0, 0, 1280.0f, kHeight, {18, 15, 22, 240});
    OsuDraw::fillRect(r, 0, kHeight - 2.0f, 1280.0f, 2.0f, {255, 102, 170, 90});

    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool click = input.uiConfirmClick();
    bool otherClicksAllowed = !settingsOpen;

    ToolbarAction action = ToolbarAction::None;

    // 1. Settings button (left)
    bool hoverSet = OsuDraw::pointInRect(px, py, 0, 0, 74, kHeight);
    if (settingsOpen || hoverSet) {
        OsuDraw::fillRect(r, 0, 0, 74, kHeight, settingsOpen ? core::OsuColour::purpleDark() : SDL_Color{55, 45, 70, 200});
    }
    if (settingsOpen) {
        OsuDraw::fillRect(r, 0, kHeight - 3.0f, 74, 3.0f, core::OsuColour::pink());
    }
    fonts.drawTextCentered(core::L("OPC", "OPT"), 37.0f, kHeight * 0.5f, FontSize::Small, core::OsuColour::white(), true);
    if (click && hoverSet) action = ToolbarAction::ToggleSettings;

    // 2. Ruleset selector buttons: osu! and osu!mania
    float rx = 86.0f;
    auto drawModeBtn = [&](float bx, float bw, SDL_Texture* icon, const char* label, bool active, ToolbarAction act) {
        bool hov = otherClicksAllowed && OsuDraw::pointInRect(px, py, bx, 0, bw, kHeight);
        if (hov) OsuDraw::fillRect(r, bx, 0, bw, kHeight, {255, 255, 255, 22});
        if (active) OsuDraw::fillRect(r, bx + 8.0f, kHeight - 3.0f, bw - 16.0f, 3.0f, core::OsuColour::pink());
        SDL_Color tint = active ? core::OsuColour::white() : core::OsuColour::gray(0.68f);
        if (icon) {
            OsuDraw::drawTextureTinted(r, icon, {static_cast<int>(bx + 12), 10, 24, 24}, tint);
            fonts.drawText(label, bx + 42.0f, 12.0f, FontSize::Small, tint, active);
        } else {
            fonts.drawTextCentered(label, bx + bw * 0.5f, kHeight * 0.5f, FontSize::Small, tint, active);
        }
        if (click && hov) action = act;
    };

    drawModeBtn(rx, 92.0f, assets.iconOsu, "osu!", activeMode == beatmap::ModeFilter::Standard, ToolbarAction::SelectStandard);
    rx += 96.0f;
    drawModeBtn(rx, 114.0f, assets.iconMania, "mania", activeMode == beatmap::ModeFilter::Mania, ToolbarAction::SelectMania);
    rx += 122.0f;

    // 3. Import SD button
    float impW = 148.0f;
    bool hoverImp = otherClicksAllowed && OsuDraw::pointInRect(px, py, rx, 6.0f, impW, 32.0f);
    OsuDraw::fillRoundedRect(r, rx, 6.0f, impW, 32.0f, 16.0f,
                             hoverImp ? core::OsuColour::blue() : core::OsuColour::fromHex(0x283444));
    if (assets.iconRefresh) {
        OsuDraw::drawTextureTinted(r, assets.iconRefresh, {static_cast<int>(rx + 10), 12, 20, 20}, core::OsuColour::white());
    }
    fonts.drawText(core::L("Importar SD", "Import SD"), rx + 36.0f, 12.0f, FontSize::Small, core::OsuColour::white(), true);
    if (click && hoverImp) action = ToolbarAction::ImportSd;

    // 4. Now playing mini pill (center-right)
    float npX = 560.0f;
    float npW = 360.0f;
    bool hoverNp = otherClicksAllowed && OsuDraw::pointInRect(px, py, npX, 5.0f, npW, 34.0f);
    OsuDraw::fillRoundedRect(r, npX, 5.0f, npW, 34.0f, 17.0f,
                             hoverNp ? SDL_Color{55, 45, 70, 220} : SDL_Color{32, 26, 40, 210});
    if (assets.iconAudio) {
        OsuDraw::drawTextureTinted(r, assets.iconAudio, {static_cast<int>(npX + 10), 12, 20, 20},
                                   musicPlaying ? core::OsuColour::pink() : core::OsuColour::gray(0.6f));
    }
    std::string songLabel = nowPlayingTitle.empty() ? core::L("Sin pista", "No track") : nowPlayingTitle;
    fonts.drawTextClipped(songLabel, npX + 36.0f, 12.0f, npW - 50.0f, FontSize::Small, core::OsuColour::white(), false);
    if (click && hoverNp) action = ToolbarAction::ToggleMusic;

    // 5. Right telemetry: Input source badge + Gyro dot + FPS + Clock
    float rightX = 1266.0f;
    time_t now = time(nullptr);
    struct tm tmb{};
    localtime_r(&now, &tmb);
    char clk[16];
    snprintf(clk, sizeof(clk), "%02d:%02d", tmb.tm_hour, tmb.tm_min);
    fonts.drawTextRight(clk, rightX, 12.0f, FontSize::Small, core::OsuColour::white(), true);
    rightX -= 58.0f;

    if (showFps) {
        char fbuf[20];
        snprintf(fbuf, sizeof(fbuf), "%.0f FPS", fps);
        fonts.drawTextRight(fbuf, rightX, 12.0f, FontSize::Small, core::OsuColour::lime(), true);
        rightX -= 76.0f;
    }

    SDL_Color srcCol = core::OsuColour::gray(0.75f);
    switch (input.lastInputSource()) {
        case input::InputSource::Gyro:     srcCol = core::OsuColour::blue(); break;
        case input::InputSource::Touch:    srcCol = core::OsuColour::pink(); break;
        case input::InputSource::Stick:    srcCol = core::OsuColour::lime(); break;
        case input::InputSource::Mouse:    srcCol = core::OsuColour::blueLight(); break;
        case input::InputSource::Keyboard: srcCol = core::OsuColour::purpleLight(); break;
        case input::InputSource::Buttons:  srcCol = core::OsuColour::yellow(); break;
    }
    float badgeW = 82.0f;
    OsuDraw::fillRoundedRect(r, rightX - badgeW, 10.0f, badgeW, 24.0f, 12.0f, {30, 26, 38, 220});
    OsuDraw::drawRoundedOutline(r, rightX - badgeW, 10.0f, badgeW, 24.0f, 12.0f, srcCol);
    fonts.drawTextCentered(input.lastInputSourceName(), rightX - badgeW * 0.5f, 22.0f, FontSize::Small, srcCol, true);

    return action;
}

} // namespace osu::ui
