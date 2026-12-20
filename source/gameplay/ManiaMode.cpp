#include "gameplay/ManiaMode.hpp"

#include <algorithm>
#include <cmath>

namespace osu::gameplay {

void ManiaMode::start(const beatmap::Beatmap& map) {
    m_map = &map;
    m_keyCount = std::clamp(map.info.keyCount, 1, 9);
    m_states.assign(map.hitObjects.size(), NoteState{});
    m_laneHeld.fill(false);
    m_lanePrevHeld.fill(false);
    m_laneFlash.fill(0.0f);
    m_lastJudgeText.clear();
    m_judgeTimer = 0.0f;

    m_result = PlayResult{};
    m_result.mode = beatmap::GameMode::Mania;
    m_result.hp = 1.0f;

    m_laneW = (m_keyCount <= 4) ? 104.0f : (m_keyCount <= 6 ? 88.0f : (m_keyCount == 7 ? 78.0f : 68.0f));
    m_stageW = m_laneW * m_keyCount;
    m_stageX = (1280.0f - m_stageW) * 0.5f;

    float od = std::clamp(map.info.od, 0.0f, 10.0f);
    m_wMax  = 16.5;
    m_w300  = 64.0 - 3.0 * od;
    m_w200  = 97.0 - 3.0 * od;
    m_w100  = 127.0 - 3.0 * od;
    m_w50   = 151.0 - 3.0 * od;
    m_wMiss = 188.0 - 3.0 * od;
}

SDL_Color ManiaMode::laneColor(int lane, int keyCount) const {
    if (keyCount == 4) {
        return (lane == 1 || lane == 2) ? core::OsuColour::blue() : core::OsuColour::white();
    }
    if (keyCount == 5) {
        if (lane == 2) return core::OsuColour::yellow();
        return (lane == 1 || lane == 3) ? core::OsuColour::blue() : core::OsuColour::white();
    }
    if (keyCount == 7) {
        if (lane == 3) return core::OsuColour::yellow();
        return (lane == 1 || lane == 5) ? core::OsuColour::blue() : core::OsuColour::white();
    }
    return (lane % 2 == 1) ? core::OsuColour::blue() : core::OsuColour::white();
}

void ManiaMode::applyJudgement(core::HitResult res, float errMs, audio::AudioEngine& audio, int hitSound) {
    m_lastJudgeColor = core::OsuColour::forHitResult(res);
    m_judgeTimer = 0.55f;

    switch (res) {
        case core::HitResult::Perfect:
            ++m_result.countMax; ++m_result.combo;
            m_result.score += 320 + m_result.combo * 2;
            m_result.hp = std::min(1.0f, m_result.hp + 0.05f);
            m_result.hitErrors.push_back(errMs);
            audio.playHitSound(hitSound);
            m_lastJudgeText = "MAX";
            break;
        case core::HitResult::Great:
            ++m_result.count300; ++m_result.combo;
            m_result.score += 300 + m_result.combo * 2;
            m_result.hp = std::min(1.0f, m_result.hp + 0.04f);
            m_result.hitErrors.push_back(errMs);
            audio.playHitSound(hitSound);
            m_lastJudgeText = "300";
            break;
        case core::HitResult::Good:
            ++m_result.count200; ++m_result.combo;
            m_result.score += 200 + m_result.combo;
            m_result.hp = std::min(1.0f, m_result.hp + 0.02f);
            m_result.hitErrors.push_back(errMs);
            audio.playHitSound(hitSound);
            m_lastJudgeText = "200";
            break;
        case core::HitResult::Ok:
            ++m_result.count100; ++m_result.combo;
            m_result.score += 100;
            m_result.hitErrors.push_back(errMs);
            audio.playHitSound(hitSound);
            m_lastJudgeText = "100";
            break;
        case core::HitResult::Meh:
            ++m_result.count50;
            m_result.combo = 0;
            m_result.score += 50;
            m_result.hp = std::max(0.0f, m_result.hp - 0.02f);
            m_result.hitErrors.push_back(errMs);
            audio.playHitSound(hitSound);
            m_lastJudgeText = "50";
            break;
        default: {
            ++m_result.countMiss;
            if (m_result.combo >= 15) audio.playSfx(audio::Sfx::ComboBreak);
            m_result.combo = 0;
            float missDrain = 0.06f + std::clamp(m_map ? m_map->info.hp : 5.0f, 1.0f, 10.0f) * 0.012f;
            m_result.hp = std::max(0.0f, m_result.hp - missDrain);
            m_lastJudgeText = "MISS";
            break;
        }
    }

    if (m_result.hp <= 0.0f) {
        m_result.hp = 0.0f;
        m_result.failed = true;
        m_result.passed = false;
        m_result.finished = true;
        m_result.rank = core::ScoreRank::F;
    }

    if (m_result.combo > m_result.maxCombo) m_result.maxCombo = m_result.combo;
    recalcAccuracy(m_result);
}

void ManiaMode::update(double timeMs, float dt,
                       const input::InputManager& input,
                       const core::Config& cfg,
                       audio::AudioEngine& audio) {
    if (!m_map || m_result.failed || m_result.finished) return;

    m_hitY = cfg.maniaUpscroll ? 132.0f : 588.0f;
    m_judgeTimer = std::max(0.0f, m_judgeTimer - dt);

    m_lanePrevHeld = m_laneHeld;
    m_laneHeld.fill(false);

    // 1. Mapped physical Switch buttons + standard PC USB keyboard bindings per lane
    const auto& binds = cfg.maniaBindings[m_keyCount];
    uint64_t buttons = input.buttons();
    static constexpr HidKeyboardKey kKb4[] = {HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_J, HidKeyboardKey_K};
    static constexpr HidKeyboardKey kKb5[] = {HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_Space, HidKeyboardKey_J, HidKeyboardKey_K};
    static constexpr HidKeyboardKey kKb6[] = {HidKeyboardKey_S, HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_J, HidKeyboardKey_K, HidKeyboardKey_L};
    static constexpr HidKeyboardKey kKb7[] = {HidKeyboardKey_S, HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_Space, HidKeyboardKey_J, HidKeyboardKey_K, HidKeyboardKey_L};
    static constexpr HidKeyboardKey kKb8[] = {HidKeyboardKey_A, HidKeyboardKey_S, HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_J, HidKeyboardKey_K, HidKeyboardKey_L, HidKeyboardKey_Semicolon};
    static constexpr HidKeyboardKey kKb9[] = {HidKeyboardKey_A, HidKeyboardKey_S, HidKeyboardKey_D, HidKeyboardKey_F, HidKeyboardKey_Space, HidKeyboardKey_J, HidKeyboardKey_K, HidKeyboardKey_L, HidKeyboardKey_Semicolon};

    const HidKeyboardKey* kbArr = nullptr;
    if (m_keyCount == 4) kbArr = kKb4;
    else if (m_keyCount == 5) kbArr = kKb5;
    else if (m_keyCount == 6) kbArr = kKb6;
    else if (m_keyCount == 7) kbArr = kKb7;
    else if (m_keyCount == 8) kbArr = kKb8;
    else if (m_keyCount == 9) kbArr = kKb9;

    for (int lane = 0; lane < m_keyCount; ++lane) {
        if (lane < static_cast<int>(binds.size()) && binds[lane] != 0) {
            if ((buttons & binds[lane]) != 0) m_laneHeld[lane] = true;
        }
        if (kbArr && input.keyHeld(kbArr[lane])) {
            m_laneHeld[lane] = true;
        }
    }

    // 2. Simultaneous multi-touch direct lane tapping/holding
    if (cfg.touchGameplayMania) {
        for (const auto& f : input.fingers()) {
            if (!f.active || f.ended) continue;
            if (f.y < 60.0f) continue; // ignore top toolbar pause taps
            if (f.x >= m_stageX - 40.0f && f.x <= m_stageX + m_stageW + 40.0f) {
                int lane = std::clamp(static_cast<int>((f.x - m_stageX) / m_laneW), 0, m_keyCount - 1);
                m_laneHeld[lane] = true;
            }
        }
    }

    for (int lane = 0; lane < m_keyCount; ++lane) {
        if (m_laneHeld[lane]) m_laneFlash[lane] = 1.0f;
        else m_laneFlash[lane] = std::max(0.0f, m_laneFlash[lane] - dt * 8.0f);

        bool pressed = m_laneHeld[lane] && !m_lanePrevHeld[lane];
        if (!pressed) continue;

        // Judge earliest unjudged note in this lane within window
        for (size_t i = 0; i < m_map->hitObjects.size(); ++i) {
            const auto& obj = m_map->hitObjects[i];
            auto& st = m_states[i];
            if (obj.lane != lane || st.headJudged || st.completed) continue;
            double diff = timeMs - obj.timeMs;
            double ad = std::fabs(diff);
            if (diff < -m_wMiss) break;
            if (ad <= m_wMiss) {
                core::HitResult hr = core::HitResult::Miss;
                if (ad <= m_wMax) hr = core::HitResult::Perfect;
                else if (ad <= m_w300) hr = core::HitResult::Great;
                else if (ad <= m_w200) hr = core::HitResult::Good;
                else if (ad <= m_w100) hr = core::HitResult::Ok;
                else if (ad <= m_w50)  hr = core::HitResult::Meh;

                st.headJudged = true;
                if (obj.type == beatmap::HitObjectType::ManiaHold && hr != core::HitResult::Miss) {
                    st.holding = true;
                    audio.playHitSound(obj.hitSound);
                } else {
                    st.completed = true;
                    applyJudgement(hr, static_cast<float>(diff), audio, obj.hitSound);
                }
                break;
            }
        }
    }

    // Track LN releases & missed notes
    bool allDone = true;
    for (size_t i = 0; i < m_map->hitObjects.size(); ++i) {
        const auto& obj = m_map->hitObjects[i];
        auto& st = m_states[i];
        if (st.completed) continue;
        allDone = false;

        if (obj.type == beatmap::HitObjectType::ManiaNote) {
            if (!st.headJudged && timeMs - obj.timeMs > m_wMiss) {
                st.headJudged = true;
                st.completed = true;
                applyJudgement(core::HitResult::Miss, 0.0f, audio, obj.hitSound);
            }
        } else if (obj.type == beatmap::HitObjectType::ManiaHold) {
            if (!st.headJudged && timeMs - obj.timeMs > m_wMiss) {
                st.headJudged = true;
                st.completed = true;
                applyJudgement(core::HitResult::Miss, 0.0f, audio, obj.hitSound);
            } else if (st.holding) {
                if (timeMs >= obj.endTimeMs - m_w300) {
                    st.completed = true;
                    st.holding = false;
                    applyJudgement(core::HitResult::Perfect, 0.0f, audio, obj.hitSound);
                } else if (!m_laneHeld[obj.lane]) {
                    double rem = obj.endTimeMs - timeMs;
                    st.completed = true;
                    st.holding = false;
                    if (rem <= m_w100) applyJudgement(core::HitResult::Great, static_cast<float>(-rem), audio, obj.hitSound);
                    else if (rem <= m_wMiss) applyJudgement(core::HitResult::Ok, static_cast<float>(-rem), audio, obj.hitSound);
                    else applyJudgement(core::HitResult::Miss, 0.0f, audio, obj.hitSound);
                }
            }
        }
    }

    if (allDone && !m_map->hitObjects.empty() && timeMs > m_map->info.lengthMs + 1200.0) {
        m_result.finished = true;
        m_result.passed = true;
        m_result.rank = computeRank(m_result);
    }
}

void ManiaMode::render(SDL_Renderer* r,
                       ui::FontManager& fonts,
                       const ui::SharedAssets& /*assets*/,
                       const core::SkinManager& skins,
                       double timeMs,
                       const core::Config& cfg) {
    if (!m_map) return;

    // Argon dark translucent highway
    ui::OsuDraw::fillRect(r, m_stageX - 8.0f, 0.0f, m_stageW + 16.0f, 720.0f, {10, 8, 16, 224});
    ui::OsuDraw::fillRect(r, m_stageX - 8.0f, 0.0f, 4.0f, 720.0f, core::OsuColour::pink());
    ui::OsuDraw::fillRect(r, m_stageX + m_stageW + 4.0f, 0.0f, 4.0f, 720.0f, core::OsuColour::pink());

    // Lane dividers & press light beams
    const auto& binds = cfg.maniaBindings[m_keyCount];
    for (int lane = 0; lane < m_keyCount; ++lane) {
        float lx = m_stageX + lane * m_laneW;
        SDL_Color lc = laneColor(lane, m_keyCount);
        if (lane > 0) {
            ui::OsuDraw::fillRect(r, lx, 0.0f, 1.0f, 720.0f, {255, 255, 255, 28});
        }
        if (m_laneFlash[lane] > 0.02f) {
            uint8_t ba = static_cast<uint8_t>(m_laneFlash[lane] * 92.0f);
            ui::OsuDraw::fillRect(r, lx + 2.0f, cfg.maniaUpscroll ? m_hitY : 0.0f,
                                  m_laneW - 4.0f, cfg.maniaUpscroll ? (720.0f - m_hitY) : m_hitY,
                                  core::OsuColour::withAlpha(lc, ba));
        }

        // Receptor showing current remapped Switch button (or skin texture if available)
        float rh = 24.0f;
        SDL_Texture* keyTex = skins.maniaKey(lane, m_keyCount);
        if (keyTex) {
            SDL_Rect kdst{static_cast<int>(lx + 3.0f), static_cast<int>(m_hitY - rh * 0.65f),
                          static_cast<int>(m_laneW - 6.0f), static_cast<int>(rh * 1.3f)};
            ui::OsuDraw::drawTextureTinted(r, keyTex, kdst, m_laneHeld[lane] ? core::OsuColour::white() : core::OsuColour::gray(0.65f));
        } else {
            SDL_Color recCol = m_laneHeld[lane] ? lc : SDL_Color{34, 30, 44, 240};
            ui::OsuDraw::fillRoundedRect(r, lx + 4.0f, m_hitY - rh * 0.5f, m_laneW - 8.0f, rh, 6.0f, recCol);
            ui::OsuDraw::drawRoundedOutline(r, lx + 4.0f, m_hitY - rh * 0.5f, m_laneW - 8.0f, rh, 6.0f, lc);
        }

        uint64_t b = (lane < static_cast<int>(binds.size())) ? binds[lane] : 0;
        float labelY = cfg.maniaUpscroll ? (m_hitY - 56.0f) : (m_hitY + 34.0f);
        fonts.drawTextCentered(core::Config::buttonName(b), lx + m_laneW * 0.5f, labelY,
                               ui::FontSize::Small, m_laneHeld[lane] ? core::OsuColour::white() : core::OsuColour::gray(0.8f), true);
    }

    // Notes scroll speed calculation (pixels per millisecond)
    float pxPerMs = 0.25f + (cfg.maniaScrollSpeed * 0.028f);
    float noteH = 20.0f;

    for (size_t i = 0; i < m_map->hitObjects.size(); ++i) {
        const auto& obj = m_map->hitObjects[i];
        const auto& st = m_states[i];
        if (st.completed) continue;

        float lx = m_stageX + obj.lane * m_laneW + 5.0f;
        float nw = m_laneW - 10.0f;
        SDL_Color col = laneColor(obj.lane, m_keyCount);

        double dtHead = obj.timeMs - timeMs;
        double dtTail = obj.endTimeMs - timeMs;

        float yHead = cfg.maniaUpscroll ? (m_hitY + static_cast<float>(dtHead * pxPerMs))
                                        : (m_hitY - static_cast<float>(dtHead * pxPerMs));
        float yTail = cfg.maniaUpscroll ? (m_hitY + static_cast<float>(dtTail * pxPerMs))
                                        : (m_hitY - static_cast<float>(dtTail * pxPerMs));

        SDL_Texture* noteTex = skins.maniaNote(obj.lane, m_keyCount);
        auto drawNoteHead = [&](float yPos) {
            if (noteTex) {
                SDL_Rect ndst{static_cast<int>(lx), static_cast<int>(yPos - noteH * 0.65f),
                              static_cast<int>(nw), static_cast<int>(noteH * 1.3f)};
                SDL_RenderCopy(r, noteTex, nullptr, &ndst);
            } else {
                ui::OsuDraw::fillRoundedRect(r, lx, yPos - noteH * 0.5f, nw, noteH, 5.0f, col);
                ui::OsuDraw::fillRect(r, lx + 4.0f, yPos - 2.0f, nw - 8.0f, 4.0f, core::OsuColour::white());
            }
        };

        if (obj.type == beatmap::HitObjectType::ManiaHold) {
            if (cfg.maniaUpscroll) {
                if (yHead > 760.0f || yTail < -60.0f) continue;
                float top = std::max(m_hitY, st.holding ? m_hitY : yHead);
                float bot = std::min(720.0f, yTail);
                if (bot > top) {
                    ui::OsuDraw::fillRect(r, lx + nw * 0.16f, top, nw * 0.68f, bot - top, core::OsuColour::withAlpha(col, 155));
                }
                if (!st.holding && yHead >= 0.0f && yHead <= 720.0f) {
                    drawNoteHead(yHead);
                }
            } else {
                if (yHead < -60.0f || yTail > 760.0f) continue;
                float top = std::max(0.0f, yTail);
                float bot = std::min(m_hitY, st.holding ? m_hitY : yHead);
                if (bot > top) {
                    ui::OsuDraw::fillRect(r, lx + nw * 0.16f, top, nw * 0.68f, bot - top, core::OsuColour::withAlpha(col, 155));
                }
                if (!st.holding && yHead >= 0.0f && yHead <= 720.0f) {
                    drawNoteHead(yHead);
                }
            }
        } else {
            if (yHead < -40.0f || yHead > 760.0f) continue;
            drawNoteHead(yHead);
        }
    }

    // Center Judgement popup & combo
    float judgeY = cfg.maniaUpscroll ? 300.0f : 265.0f;
    if (m_judgeTimer > 0.0f && !m_lastJudgeText.empty()) {
        uint8_t a = static_cast<uint8_t>(std::min(1.0f, m_judgeTimer / 0.25f) * 255.0f);
        float scaleBoost = (m_judgeTimer > 0.45f) ? 6.0f : 0.0f;
        fonts.drawTextCentered(m_lastJudgeText, 640.0f, judgeY - scaleBoost, ui::FontSize::Title,
                               core::OsuColour::withAlpha(m_lastJudgeColor, a), true);
    }

    // Hit error bar (compact official style under judgement)
    float ebX = 640.0f;
    float ebY = cfg.maniaUpscroll ? 168.0f : 550.0f;
    ui::OsuDraw::fillRect(r, ebX - 110.0f, ebY - 2.0f, 220.0f, 4.0f, {255, 255, 255, 45});
    ui::OsuDraw::fillRect(r, ebX - 1.0f, ebY - 8.0f, 2.0f, 16.0f, core::OsuColour::white());
    int startErr = std::max(0, static_cast<int>(m_result.hitErrors.size()) - 14);
    for (int i = startErr; i < static_cast<int>(m_result.hitErrors.size()); ++i) {
        float err = std::clamp(m_result.hitErrors[i], -150.0f, 150.0f);
        float ex = ebX + (err / 150.0f) * 105.0f;
        SDL_Color ec = std::fabs(err) < 45.0f ? core::OsuColour::blueLight()
                                              : (std::fabs(err) < 95.0f ? core::OsuColour::greenLight() : core::OsuColour::yellow());
        ui::OsuDraw::fillRect(r, ex - 1.0f, ebY - 6.0f, 2.0f, 12.0f, ec);
    }
}

} // namespace osu::gameplay
