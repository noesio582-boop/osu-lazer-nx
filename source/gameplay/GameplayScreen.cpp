#include "gameplay/GameplayScreen.hpp"
#include "beatmap/BeatmapParser.hpp"
#include "core/Localization.hpp"
#include "core/Logger.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace osu::gameplay {

void GameplayScreen::shutdown() {
    if (m_bgTex) {
        SDL_DestroyTexture(m_bgTex);
        m_bgTex = nullptr;
    }
}

bool GameplayScreen::start(SDL_Renderer* r,
                           const beatmap::BeatmapSummary& summary,
                           const core::Config& cfg,
                           audio::AudioEngine& audio) {
    shutdown();
    if (!beatmap::BeatmapParser::parseFull(summary.osuPath, m_map)) {
        core::Logger::error("Gameplay: failed to parse full beatmap %s", summary.osuPath.c_str());
        return false;
    }

    if (!m_map.info.backgroundPath.empty()) {
        m_bgTex = IMG_LoadTexture(r, m_map.info.backgroundPath.c_str());
        if (m_bgTex) SDL_SetTextureBlendMode(m_bgTex, SDL_BLENDMODE_BLEND);
    }

    if (m_map.info.mode == beatmap::GameMode::Mania) {
        m_mania.start(m_map);
    } else {
        m_std.start(m_map);
    }

    m_paused = false;
    m_pauseSel = 0;
    m_failed = false;
    m_failSel = 0;
    m_musicStarted = false;

    double leadIn = std::max(1200, m_map.info.audioLeadInMs);
    audio.stopMusic();
    audio.startClock(leadIn, cfg.audioOffsetMs);
    m_lastTimeMs = -leadIn;

    core::Logger::info("Gameplay started: %s [%s] mode=%d objs=%zu",
                       m_map.info.title.c_str(), m_map.info.version.c_str(),
                       static_cast<int>(m_map.info.mode), m_map.hitObjects.size());
    return true;
}

void GameplayScreen::pauseAudio(audio::AudioEngine& audio) {
    m_paused = true;
    m_pauseSel = 0;
    audio.pauseClock();
    audio.pauseMusic();
}

void GameplayScreen::resumeAudio(audio::AudioEngine& audio) {
    m_paused = false;
    audio.resumeClock();
    if (m_musicStarted) audio.resumeMusic();
}

const PlayResult& GameplayScreen::result() const {
    return (m_map.info.mode == beatmap::GameMode::Mania) ? m_mania.result() : m_std.result();
}

GameplayAction GameplayScreen::update(float dt,
                                      const input::InputManager& input,
                                      const core::Config& cfg,
                                      audio::AudioEngine& audio,
                                      bool blockedByOverlay) {
    if (blockedByOverlay) return GameplayAction::None;

    uint64_t down = input.buttonsDown();
    uint64_t nav = input.navDown();
    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool tap = input.uiConfirmClick();

    // Fail overlay navigation
    if (m_failed) {
        if (nav & (HidNpadButton_Down | HidNpadButton_Up | HidNpadButton_Left | HidNpadButton_Right)) {
            m_failSel = 1 - m_failSel;
            audio.playSfx(audio::Sfx::UiHover);
        }
        if (down & HidNpadButton_B) {
            audio.stopMusic();
            audio.playSfx(audio::Sfx::MenuBack);
            return GameplayAction::ExitToSelect;
        }
        for (int i = 0; i < 2; ++i) {
            float by = 398.0f + i * 74.0f;
            if (ui::OsuDraw::pointInShearedRect(px, py, 470.0f, by, 340.0f, 58.0f, 16.0f)) {
                if (input.pointerMoved() && m_failSel != i) {
                    m_failSel = i;
                    audio.playSfx(audio::Sfx::UiHover);
                }
                if (tap) {
                    m_failSel = i;
                    down |= HidNpadButton_A;
                    break;
                }
            }
        }
        if (down & HidNpadButton_A) {
            if (m_failSel == 0) {
                audio.playSfx(audio::Sfx::Restart);
                return GameplayAction::Retry;
            } else {
                audio.stopMusic();
                audio.playSfx(audio::Sfx::MenuBack);
                return GameplayAction::ExitToSelect;
            }
        }
        return GameplayAction::None;
    }

    // Pause trigger (+ button OR top-right touch icon)
    if (!m_paused) {
        bool touchPause = input.primaryTouchBegan() && px >= 1190.0f && py <= 72.0f;
        if ((down & HidNpadButton_Plus) || touchPause) {
            pauseAudio(audio);
            audio.playSfx(audio::Sfx::DrawerOpen);
            return GameplayAction::None;
        }

        double timeMs = audio.clockMs();
        m_lastTimeMs = timeMs;
        if (!m_musicStarted && timeMs >= 0.0) {
            m_musicStarted = true;
            if (!m_map.info.audioPath.empty()) {
                audio.playMusic(m_map.info.audioPath, 0.0, false);
            }
            audio.notifyMusicStartedAtZero();
            timeMs = 0.0;
        }

        if (m_map.info.mode == beatmap::GameMode::Mania) {
            m_mania.update(timeMs, dt, input, cfg, audio);
        } else {
            m_std.update(timeMs, dt, input, cfg, audio);
        }

        if (result().failed) {
            m_failed = true;
            m_failSel = 0;
            audio.pauseClock();
            audio.stopMusic();
            audio.playSfx(audio::Sfx::Fail);
            return GameplayAction::None;
        }

        if (result().finished && !result().failed) {
            audio.stopMusic();
            return GameplayAction::Finished;
        }
        return GameplayAction::None;
    }

    // Pause Menu navigation
    if (down & (HidNpadButton_Plus | HidNpadButton_B)) {
        resumeAudio(audio);
        audio.playSfx(audio::Sfx::DrawerClose);
        return GameplayAction::None;
    }
    if (nav & HidNpadButton_Down) { m_pauseSel = (m_pauseSel + 1) % 4; audio.playSfx(audio::Sfx::UiHover); }
    if (nav & HidNpadButton_Up)   { m_pauseSel = (m_pauseSel + 3) % 4; audio.playSfx(audio::Sfx::UiHover); }

    for (int i = 0; i < 4; ++i) {
        float by = 260.0f + i * 74.0f;
        if (ui::OsuDraw::pointInShearedRect(px, py, 470.0f, by, 340.0f, 58.0f, 16.0f)) {
            if (input.pointerMoved() && m_pauseSel != i) {
                m_pauseSel = i;
                audio.playSfx(audio::Sfx::UiHover);
            }
            if (tap) {
                m_pauseSel = i;
                down |= HidNpadButton_A;
                break;
            }
        }
    }

    if (down & HidNpadButton_A) {
        if (m_pauseSel == 0) {
            resumeAudio(audio);
            audio.playSfx(audio::Sfx::DrawerClose);
        } else if (m_pauseSel == 1) {
            audio.playSfx(audio::Sfx::Restart);
            return GameplayAction::Retry;
        } else if (m_pauseSel == 2) {
            return GameplayAction::OpenSettings;
        } else {
            audio.stopMusic();
            audio.playSfx(audio::Sfx::MenuBack);
            return GameplayAction::ExitToSelect;
        }
    }

    return GameplayAction::None;
}

void GameplayScreen::render(SDL_Renderer* r,
                            ui::FontManager& fonts,
                            const ui::SharedAssets& assets,
                            const core::SkinManager& skins,
                            const input::InputManager& input,
                            const core::Config& cfg,
                            const audio::AudioEngine& /*audio*/) {
    // Background cover with user's Background Dim
    uint8_t dimA = static_cast<uint8_t>(std::clamp(cfg.backgroundDim, 0, 100) * 2.55f);
    ui::OsuDraw::drawTextureCover(r, m_bgTex ? m_bgTex : assets.menuBg2, 1280, 720, dimA);

    double timeMs = m_lastTimeMs;
    if (m_map.info.mode == beatmap::GameMode::Mania) {
        m_mania.render(r, fonts, assets, skins, timeMs, cfg);
    } else {
        m_std.render(r, fonts, assets, skins, timeMs, input, cfg);
    }

    // Official osu!lazer Argon HUD
    const PlayResult& res = result();

    // Top-left HP bar
    ui::OsuDraw::fillRoundedRect(r, 20.0f, 18.0f, 320.0f, 18.0f, 9.0f, {20, 16, 28, 220});
    SDL_Color hpCol = res.hp > 0.4f ? core::OsuColour::blueLight() : core::OsuColour::redLight();
    ui::OsuDraw::fillRoundedRect(r, 22.0f, 20.0f, 316.0f * std::clamp(res.hp, 0.0f, 1.0f), 14.0f, 7.0f, hpCol);

    // Top-center Score & Accuracy
    char sb[40];
    snprintf(sb, sizeof(sb), "%08lld", static_cast<long long>(res.score));
    fonts.drawTextCentered(sb, 640.0f, 30.0f, ui::FontSize::Title, core::OsuColour::white(), true);
    char ab[24];
    snprintf(ab, sizeof(ab), "%.2f%%", res.accuracy);
    fonts.drawTextCentered(ab, 640.0f, 64.0f, ui::FontSize::Body, core::OsuColour::blueLight(), true);

    // Top-right progress pie + Pause touch button
    float progress = (m_map.info.lengthMs > 0) ? std::clamp(static_cast<float>(timeMs / m_map.info.lengthMs), 0.0f, 1.0f) : 0.0f;
    float pCx = 1236.0f;
    float pCy = 36.0f;
    ui::OsuDraw::fillCircle(r, pCx, pCy, 22.0f, {20, 16, 28, 210});
    ui::OsuDraw::fillRingArc(r, pCx, pCy, 22.0f, 17.0f, -1.5708f, -1.5708f + progress * 6.28318f, core::OsuColour::pink());
    fonts.drawTextCentered("II", pCx, pCy, ui::FontSize::Small, core::OsuColour::white(), true);

    // Bottom-left Combo counter
    char cb[24];
    snprintf(cb, sizeof(cb), "%dx", res.combo);
    fonts.drawText(cb, 26.0f, 644.0f, ui::FontSize::Display, core::OsuColour::white(), true);

    // Standard mode: show compact K1/K2 overlay + R3 recenter hint
    if (m_map.info.mode == beatmap::GameMode::Standard) {
        ui::OsuDraw::fillRoundedRect(r, 1188.0f, 298.0f, 70.0f, 52.0f, 10.0f,
                                     m_std.k1Held() ? core::OsuColour::pink() : SDL_Color{24, 20, 32, 200});
        fonts.drawTextCentered(core::Config::buttonName(cfg.stdClick1), 1223.0f, 324.0f, ui::FontSize::Small, core::OsuColour::white(), true);

        ui::OsuDraw::fillRoundedRect(r, 1188.0f, 360.0f, 70.0f, 52.0f, 10.0f,
                                     m_std.k2Held() ? core::OsuColour::blue() : SDL_Color{24, 20, 32, 200});
        fonts.drawTextCentered(core::Config::buttonName(cfg.stdClick2), 1223.0f, 386.0f, ui::FontSize::Small, core::OsuColour::white(), true);

        fonts.drawTextRight(core::L("[R3] Recentrar giro", "[R3] Recenter gyro"), 1258.0f, 682.0f, ui::FontSize::Small, core::OsuColour::gray(0.8f), false);
    }

    // Fail Overlay
    if (m_failed) {
        ui::OsuDraw::fillRect(r, 0, 0, 1280.0f, 720.0f, {24, 6, 12, 220});
        fonts.drawTextCentered(core::L("HAS FALLADO", "FAILED"), 640.0f, 182.0f, ui::FontSize::Display, core::OsuColour::redLight(), true);
        fonts.drawTextCentered(m_map.info.title + " [" + m_map.info.version + "]",
                               640.0f, 234.0f, ui::FontSize::Body, core::OsuColour::white(), false);

        ui::OsuDraw::fillRoundedRect(r, 380.0f, 278.0f, 520.0f, 88.0f, 12.0f, {36, 12, 20, 230});
        ui::OsuDraw::drawRoundedOutline(r, 380.0f, 278.0f, 520.0f, 88.0f, 12.0f, core::OsuColour::redLight());
        char stats[96];
        snprintf(stats, sizeof(stats), core::L("Puntos: %lld   |   Precisión: %.2f%%   |   Combo máx: %dx",
                                               "Score: %lld   |   Accuracy: %.2f%%   |   Max Combo: %dx"),
                 static_cast<long long>(res.score), res.accuracy, res.maxCombo);
        fonts.drawTextCentered(stats, 640.0f, 322.0f, ui::FontSize::Small, core::OsuColour::gray(0.92f), true);

        const char* opts[2] = {core::L("REINTENTAR", "RETRY"), core::L("SALIR A CANCIONES", "EXIT TO SONGS")};
        uint32_t cols[2] = {0x66ccff, 0xea4488};
        for (int i = 0; i < 2; ++i) {
            float by = 398.0f + i * 74.0f;
            bool sel = (i == m_failSel);
            SDL_Color c = core::OsuColour::fromHex(cols[i], sel ? 255 : 195);
            ui::OsuDraw::fillShearedRect(r, 470.0f, by, 340.0f, 58.0f, 16.0f, c);
            if (sel) {
                ui::OsuDraw::drawShearedOutline(r, 468.0f, by - 2.0f, 344.0f, 62.0f, 16.0f, core::OsuColour::white());
            }
            fonts.drawTextCentered(opts[i], 648.0f, by + 29.0f, ui::FontSize::Body, core::OsuColour::white(), true);
        }
    }

    // Pause Overlay
    if (m_paused) {
        ui::OsuDraw::fillRect(r, 0, 0, 1280.0f, 720.0f, {10, 8, 16, 200});
        fonts.drawTextCentered(core::L("PAUSA", "PAUSED"), 640.0f, 168.0f, ui::FontSize::Display, core::OsuColour::white(), true);
        fonts.drawTextCentered(m_map.info.title + " [" + m_map.info.version + "]",
                               640.0f, 218.0f, ui::FontSize::Body, core::OsuColour::pinkLight(), false);

        const char* opts[4] = {
            core::L("CONTINUAR", "RESUME"),
            core::L("REINTENTAR", "RETRY"),
            core::L("OPCIONES (GIRO / MANIA)", "OPTIONS (GYRO / MANIA)"),
            core::L("SALIR A CANCIONES", "EXIT TO SONGS")
        };
        uint32_t cols[4] = {0x66ccff, 0x88da20, 0x8866ee, 0xea4488};
        for (int i = 0; i < 4; ++i) {
            float by = 260.0f + i * 74.0f;
            bool sel = (i == m_pauseSel);
            SDL_Color c = core::OsuColour::fromHex(cols[i], sel ? 255 : 195);
            ui::OsuDraw::fillShearedRect(r, 470.0f, by, 340.0f, 58.0f, 16.0f, c);
            if (sel) {
                ui::OsuDraw::drawShearedOutline(r, 468.0f, by - 2.0f, 344.0f, 62.0f, 16.0f, core::OsuColour::white());
            }
            fonts.drawTextCentered(opts[i], 648.0f, by + 29.0f, ui::FontSize::Body, core::OsuColour::white(), true);
        }
    }
}

} // namespace osu::gameplay
