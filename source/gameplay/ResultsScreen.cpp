#include "gameplay/ResultsScreen.hpp"
#include "core/Localization.hpp"
#include "core/OsuColour.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cstdio>

namespace osu::gameplay {

void ResultsScreen::shutdown() {
    if (m_bgTex) {
        SDL_DestroyTexture(m_bgTex);
        m_bgTex = nullptr;
    }
}

void ResultsScreen::setResults(const beatmap::BeatmapSummary& summary,
                               const PlayResult& result,
                               core::ScoreStore& scores,
                               audio::AudioEngine& audio) {
    shutdown();
    m_summary = summary;
    m_result = result;
    m_result.rank = computeRank(m_result);
    m_sel = 1;

    core::LocalScore ls;
    ls.score = m_result.score;
    ls.accuracy = m_result.accuracy;
    ls.maxCombo = m_result.maxCombo;
    ls.rank = m_result.rank;
    ls.valid = true;
    m_isNewBest = scores.submit(summary.scoreKey, ls);

    if (m_result.rank == core::ScoreRank::X || m_result.rank == core::ScoreRank::S) {
        audio.playSfx(audio::Sfx::RankPass);
        audio.playSfx(audio::Sfx::ApplauseS);
    } else if (m_result.rank == core::ScoreRank::A) {
        audio.playSfx(audio::Sfx::RankPass);
        audio.playSfx(audio::Sfx::ApplauseA);
    } else {
        audio.playSfx(audio::Sfx::RankPass);
        audio.playSfx(audio::Sfx::ApplauseB);
    }
}

ResultsAction ResultsScreen::update(float /*dt*/, const input::InputManager& input, audio::AudioEngine& audio) {
    uint64_t down = input.buttonsDown();
    uint64_t nav = input.navDown();
    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool tap = input.uiConfirmClick();

    if (nav & (HidNpadButton_Left | HidNpadButton_Right)) {
        m_sel = 1 - m_sel;
        audio.playSfx(audio::Sfx::UiHover);
    }
    if (down & HidNpadButton_B) {
        audio.playSfx(audio::Sfx::MenuBack);
        return ResultsAction::BackToSelect;
    }

    if (py >= 610.0f && py <= 676.0f) {
        if (px >= 340.0f && px <= 610.0f) {
            if (input.pointerMoved() && m_sel != 0) { m_sel = 0; audio.playSfx(audio::Sfx::UiHover); }
            if (tap) { audio.playSfx(audio::Sfx::Restart); return ResultsAction::Retry; }
        }
        if (px >= 660.0f && px <= 960.0f) {
            if (input.pointerMoved() && m_sel != 1) { m_sel = 1; audio.playSfx(audio::Sfx::UiHover); }
            if (tap) { audio.playSfx(audio::Sfx::MenuSelect); return ResultsAction::BackToSelect; }
        }
    }

    if (down & HidNpadButton_A) {
        if (m_sel == 0) {
            audio.playSfx(audio::Sfx::Restart);
            return ResultsAction::Retry;
        } else {
            audio.playSfx(audio::Sfx::MenuSelect);
            return ResultsAction::BackToSelect;
        }
    }

    return ResultsAction::None;
}

void ResultsScreen::render(SDL_Renderer* r,
                           ui::FontManager& fonts,
                           const ui::SharedAssets& assets,
                           const ui::TrianglesBackground& triangles) {
    if (!m_bgTex && !m_summary.backgroundPath.empty()) {
        m_bgTex = IMG_LoadTexture(r, m_summary.backgroundPath.c_str());
    }
    ui::OsuDraw::drawTextureCover(r, m_bgTex ? m_bgTex : assets.menuBg1, 1280, 720, 165);
    triangles.render(r, 1280, 720, core::OsuColour::forRank(m_result.rank), 26);

    // Header
    ui::OsuDraw::fillRect(r, 0, 44.0f, 1280.0f, 92.0f, {16, 13, 24, 224});
    fonts.drawTextClipped(m_summary.title, 42.0f, 56.0f, 920.0f, ui::FontSize::Title, core::OsuColour::white(), true);
    fonts.drawTextClipped(m_summary.artist + "  [" + m_summary.version + "]", 42.0f, 98.0f, 920.0f, ui::FontSize::Body, core::OsuColour::pinkLight(), false);
    if (m_isNewBest) {
        ui::OsuDraw::fillRoundedRect(r, 1040.0f, 68.0f, 198.0f, 38.0f, 19.0f, core::OsuColour::yellow());
        fonts.drawTextCentered(core::L("¡NUEVO RÉCORD!", "NEW BEST!"), 1139.0f, 87.0f, ui::FontSize::Small, core::OsuColour::black(), true);
    }

    // Large Rank Badge
    SDL_Color rankCol = core::OsuColour::forRank(m_result.rank);
    ui::OsuDraw::fillRoundedRect(r, 76.0f, 180.0f, 260.0f, 260.0f, 28.0f, {20, 16, 30, 232});
    ui::OsuDraw::drawRoundedOutline(r, 76.0f, 180.0f, 260.0f, 260.0f, 28.0f, rankCol);
    fonts.drawTextCentered(core::OsuColour::rankString(m_result.rank), 206.0f, 310.0f, ui::FontSize::Display, rankCol, true);

    // Main stats card
    ui::OsuDraw::fillRoundedRect(r, 380.0f, 180.0f, 824.0f, 260.0f, 18.0f, {18, 15, 28, 228});
    char buf[64];
    snprintf(buf, sizeof(buf), "%08lld", static_cast<long long>(m_result.score));
    fonts.drawText(core::L("PUNTUACIÓN", "SCORE"), 418.0f, 200.0f, ui::FontSize::Small, core::OsuColour::blueLight(), true);
    fonts.drawText(buf, 418.0f, 222.0f, ui::FontSize::Display, core::OsuColour::white(), true);

    snprintf(buf, sizeof(buf), "%.2f%%", m_result.accuracy);
    fonts.drawText(core::L("PRECISIÓN", "ACCURACY"), 418.0f, 306.0f, ui::FontSize::Small, core::OsuColour::pinkLight(), true);
    fonts.drawText(buf, 418.0f, 330.0f, ui::FontSize::Title, core::OsuColour::white(), true);

    snprintf(buf, sizeof(buf), "%dx", m_result.maxCombo);
    fonts.drawText(core::L("COMBO MÁXIMO", "MAX COMBO"), 720.0f, 306.0f, ui::FontSize::Small, core::OsuColour::lime(), true);
    fonts.drawText(buf, 720.0f, 330.0f, ui::FontSize::Title, core::OsuColour::white(), true);

    // Judgement breakdown boxes
    auto box = [&](float bx, const char* lbl, int val, SDL_Color c) {
        ui::OsuDraw::fillRoundedRect(r, bx, 466.0f, 128.0f, 96.0f, 12.0f, {20, 16, 30, 228});
        ui::OsuDraw::fillRect(r, bx, 466.0f, 128.0f, 6.0f, c);
        fonts.drawTextCentered(lbl, bx + 64.0f, 494.0f, ui::FontSize::Small, c, true);
        char vb[16];
        snprintf(vb, sizeof(vb), "%d", val);
        fonts.drawTextCentered(vb, bx + 64.0f, 532.0f, ui::FontSize::Large, core::OsuColour::white(), true);
    };

    if (m_result.mode == beatmap::GameMode::Mania) {
        box(76.0f,  "MAX",  m_result.countMax,  core::OsuColour::blueLight());
        box(222.0f, "300",  m_result.count300,  core::OsuColour::blue());
        box(368.0f, "200",  m_result.count200,  core::OsuColour::greenLight());
        box(514.0f, "100",  m_result.count100,  core::OsuColour::green());
        box(660.0f, "50",   m_result.count50,   core::OsuColour::yellow());
        box(806.0f, "MISS", m_result.countMiss, core::OsuColour::redLight());
    } else {
        box(76.0f,  "300",  m_result.count300,  core::OsuColour::blue());
        box(240.0f, "100",  m_result.count100,  core::OsuColour::green());
        box(404.0f, "50",   m_result.count50,   core::OsuColour::yellow());
        box(568.0f, "MISS", m_result.countMiss, core::OsuColour::redLight());
    }

    // Mini Hit Error Graph (right bottom)
    ui::OsuDraw::fillRoundedRect(r, 956.0f, 466.0f, 248.0f, 96.0f, 12.0f, {20, 16, 30, 228});
    fonts.drawTextCentered(core::L("ERROR DE TIEMPO (ms)", "TIMING ERROR (ms)"), 1080.0f, 484.0f, ui::FontSize::Small, core::OsuColour::gray(0.8f), true);
    ui::OsuDraw::fillRect(r, 976.0f, 524.0f, 208.0f, 2.0f, {255, 255, 255, 90});
    int n = static_cast<int>(m_result.hitErrors.size());
    for (int i = 0; i < n; ++i) {
        float px = 976.0f + (static_cast<float>(i) / std::max(1, n - 1)) * 208.0f;
        float err = std::clamp(m_result.hitErrors[i], -150.0f, 150.0f);
        float py = 524.0f + (err / 150.0f) * 26.0f;
        ui::OsuDraw::fillRect(r, px, py, 2.0f, 2.0f, core::OsuColour::pinkLight());
    }

    // Action buttons
    ui::OsuDraw::fillShearedRect(r, 340.0f, 610.0f, 270.0f, 62.0f, 16.0f,
                                 m_sel == 0 ? core::OsuColour::blue() : core::OsuColour::fromHex(0x2a455a));
    fonts.drawTextCentered(core::L("REINTENTAR", "RETRY"), 483.0f, 641.0f, ui::FontSize::Body, core::OsuColour::white(), true);

    ui::OsuDraw::fillShearedRect(r, 660.0f, 610.0f, 300.0f, 62.0f, 16.0f,
                                 m_sel == 1 ? core::OsuColour::pink() : core::OsuColour::fromHex(0x5a2844));
    fonts.drawTextCentered(core::L("VOLVER A CANCIONES", "BACK TO SONGS"), 818.0f, 641.0f, ui::FontSize::Body, core::OsuColour::white(), true);
}

} // namespace osu::gameplay
