#include "gameplay/StandardMode.hpp"
#include "core/Localization.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace osu::gameplay {

namespace {
constexpr float kPi = 3.14159265359f;
} // namespace

void StandardMode::start(const beatmap::Beatmap& map) {
    m_map = &map;
    m_states.assign(map.hitObjects.size(), ObjState{});
    m_popups.clear();

    m_result = PlayResult{};
    m_result.mode = beatmap::GameMode::Standard;
    m_result.hp = 1.0f;

    // 4:3 playfield centered inside 1280x720
    m_scale = 630.0f / 384.0f;
    m_offX = (1280.0f - 512.0f * m_scale) * 0.5f;
    m_offY = 45.0f;

    float cs = std::clamp(map.info.cs, 0.0f, 10.0f);
    float ar = std::clamp(map.info.ar, 0.0f, 10.0f);
    float od = std::clamp(map.info.od, 0.0f, 10.0f);

    float osuRadius = 54.4f - 4.48f * cs;
    m_circleRadius = std::max(18.0f, osuRadius * m_scale);

    m_preemptMs = (ar < 5.0f) ? (1200.0 + 600.0 * (5.0 - ar) / 5.0)
                              : (1200.0 - 750.0 * (ar - 5.0) / 5.0);
    m_fadeInMs = (ar < 5.0f) ? (800.0 + 400.0 * (5.0 - ar) / 5.0)
                             : (800.0 - 500.0 * (ar - 5.0) / 5.0);

    m_win300 = 80.0 - 6.0 * od;
    m_win100 = 140.0 - 8.0 * od;
    m_win50  = 200.0 - 10.0 * od;
    m_lastDrainMs = 0.0;
}

beatmap::Vec2 StandardMode::toScreen(float ox, float oy) const {
    return {m_offX + ox * m_scale, m_offY + oy * m_scale};
}

beatmap::Vec2 StandardMode::sampleSlider(const beatmap::HitObject& obj, double progress01) const {
    if (obj.curvePoints.empty()) return {obj.x, obj.y};
    if (obj.curvePoints.size() == 1) return obj.curvePoints[0];
    double p = std::clamp(progress01, 0.0, 1.0);
    double idxF = p * (obj.curvePoints.size() - 1);
    size_t i0 = static_cast<size_t>(idxF);
    size_t i1 = std::min(obj.curvePoints.size() - 1, i0 + 1);
    float frac = static_cast<float>(idxF - i0);
    return {
        obj.curvePoints[i0].x + (obj.curvePoints[i1].x - obj.curvePoints[i0].x) * frac,
        obj.curvePoints[i0].y + (obj.curvePoints[i1].y - obj.curvePoints[i0].y) * frac
    };
}

void StandardMode::applyJudgement(core::HitResult res, float errMs, float sx, float sy,
                                  audio::AudioEngine& audio, int hitSound) {
    JudgementPopup pop;
    pop.x = sx;
    pop.y = sy;
    pop.color = core::OsuColour::forHitResult(res);

    if (res == core::HitResult::Great) {
        ++m_result.count300;
        ++m_result.combo;
        m_result.score += 300 + 300 * m_result.combo / 25;
        m_result.hp = std::min(1.0f, m_result.hp + 0.06f);
        m_result.hitErrors.push_back(errMs);
        audio.playHitSound(hitSound);
        pop.text = "300";
    } else if (res == core::HitResult::Ok) {
        ++m_result.count100;
        ++m_result.combo;
        m_result.score += 100 + 100 * m_result.combo / 25;
        m_result.hp = std::min(1.0f, m_result.hp + 0.02f);
        m_result.hitErrors.push_back(errMs);
        audio.playHitSound(hitSound);
        pop.text = "100";
    } else if (res == core::HitResult::Meh) {
        ++m_result.count50;
        ++m_result.combo;
        m_result.score += 50 + 50 * m_result.combo / 25;
        m_result.hitErrors.push_back(errMs);
        audio.playHitSound(hitSound);
        pop.text = "50";
    } else {
        ++m_result.countMiss;
        if (m_result.combo >= 15) audio.playSfx(audio::Sfx::ComboBreak);
        m_result.combo = 0;
        float missDrain = 0.10f + std::clamp(m_map ? m_map->info.hp : 5.0f, 1.0f, 10.0f) * 0.012f;
        m_result.hp = std::max(0.0f, m_result.hp - missDrain);
        if (m_result.hp <= 0.0f) {
            m_result.hp = 0.0f;
            m_result.failed = true;
            m_result.passed = false;
            m_result.finished = true;
            m_result.rank = core::ScoreRank::F;
        }
        pop.text = "X";
    }

    if (m_result.combo > m_result.maxCombo) m_result.maxCombo = m_result.combo;
    recalcAccuracy(m_result);
    m_popups.push_back(pop);
}

void StandardMode::update(double timeMs, float dt,
                          const input::InputManager& input,
                          const core::Config& cfg,
                          audio::AudioEngine& audio) {
    if (!m_map || m_result.failed || m_result.finished) return;

    uint64_t down = input.buttonsDown();
    uint64_t held = input.buttons();

    uint64_t click1Mask = cfg.stdClick1;
    uint64_t click2Mask = cfg.stdClick2;
    if (cfg.stdFaceButtonsClick) {
        click1Mask |= HidNpadButton_A;
        click2Mask |= HidNpadButton_X;
    }

    m_k1Held = (held & click1Mask) != 0 ||
               input.mouseLeftHeld() ||
               input.keyHeld(HidKeyboardKey_Z) ||
               (cfg.touchGameplayStandard && input.primaryTouchHeld());
    m_k2Held = (held & click2Mask) != 0 ||
               input.mouseRightHeld() ||
               input.keyHeld(HidKeyboardKey_X);
    bool clickDown = ((down & (click1Mask | click2Mask)) != 0) ||
                     input.mouseLeftDown() ||
                     input.mouseRightDown() ||
                     input.keyDown(HidKeyboardKey_Z) ||
                     input.keyDown(HidKeyboardKey_X) ||
                     (cfg.touchGameplayStandard && input.primaryTouchBegan());
    bool clickHeld = m_k1Held || m_k2Held;

    // Real HP drain during active gameplay
    if (timeMs > 0.0 && timeMs <= m_map->info.lengthMs && m_lastDrainMs > 0.0) {
        double dsec = (timeMs - m_lastDrainMs) / 1000.0;
        if (dsec > 0.0 && dsec < 0.2) {
            float drain = 0.014f * (0.5f + std::clamp(m_map->info.hp, 1.0f, 10.0f) * 0.14f) * static_cast<float>(dsec);
            m_result.hp = std::max(0.0f, m_result.hp - drain);
            if (m_result.hp <= 0.0f) {
                m_result.hp = 0.0f;
                m_result.failed = true;
                m_result.passed = false;
                m_result.finished = true;
                m_result.rank = core::ScoreRank::F;
                return;
            }
        }
    }
    m_lastDrainMs = timeMs;

    float ptrX = (cfg.touchGameplayStandard && (input.primaryTouchBegan() || input.primaryTouchHeld()))
                 ? input.primaryTouchX() : input.cursorX();
    float ptrY = (cfg.touchGameplayStandard && (input.primaryTouchBegan() || input.primaryTouchHeld()))
                 ? input.primaryTouchY() : input.cursorY();

    // Update popups
    for (auto& p : m_popups) p.timer += dt;
    m_popups.erase(std::remove_if(m_popups.begin(), m_popups.end(),
                                  [](const JudgementPopup& p) { return p.timer >= p.duration; }),
                   m_popups.end());

    // Process click against earliest unjudged hitobject inside hit window
    if (clickDown) {
        for (size_t i = 0; i < m_map->hitObjects.size(); ++i) {
            const auto& obj = m_map->hitObjects[i];
            auto& st = m_states[i];
            if (st.judged || obj.type == beatmap::HitObjectType::Spinner) continue;
            if (obj.type == beatmap::HitObjectType::Slider && st.headHit) continue;

            double diff = timeMs - obj.timeMs;
            if (std::fabs(diff) <= m_win50) {
                auto pos = toScreen(obj.x, obj.y);
                float d = std::hypot(ptrX - pos.x, ptrY - pos.y);
                if (d <= m_circleRadius * 1.32f) { // slight handheld touch/gyro generosity
                    core::HitResult hr = core::HitResult::Meh;
                    if (std::fabs(diff) <= m_win300) hr = core::HitResult::Great;
                    else if (std::fabs(diff) <= m_win100) hr = core::HitResult::Ok;

                    if (obj.type == beatmap::HitObjectType::Circle) {
                        st.judged = true;
                        applyJudgement(hr, static_cast<float>(diff), pos.x, pos.y, audio, obj.hitSound);
                    } else if (obj.type == beatmap::HitObjectType::Slider) {
                        st.headHit = true;
                        st.holdingSlider = true;
                        audio.playHitSound(obj.hitSound);
                    }
                    break;
                }
            } else if (diff < -m_win50) {
                break;
            }
        }
    }

    // Track active sliders, spinners, and late misses
    bool allDone = true;
    for (size_t i = 0; i < m_map->hitObjects.size(); ++i) {
        const auto& obj = m_map->hitObjects[i];
        auto& st = m_states[i];
        if (st.judged) {
            st.fadeOut = std::min(1.0f, st.fadeOut + dt * 4.0f);
            continue;
        }
        allDone = false;

        if (obj.type == beatmap::HitObjectType::Circle) {
            if (timeMs - obj.timeMs > m_win50) {
                st.judged = true;
                auto pos = toScreen(obj.x, obj.y);
                applyJudgement(core::HitResult::Miss, 0.0f, pos.x, pos.y, audio, obj.hitSound);
            }
        } else if (obj.type == beatmap::HitObjectType::Slider) {
            if (!st.headHit && timeMs - obj.timeMs > m_win50) {
                st.headHit = true;
                st.holdingSlider = false;
            }
            if (timeMs >= obj.endTimeMs) {
                st.judged = true;
                auto endPos = toScreen(sampleSlider(obj, (obj.repeats % 2 == 1) ? 1.0 : 0.0).x,
                                       sampleSlider(obj, (obj.repeats % 2 == 1) ? 1.0 : 0.0).y);
                if (st.holdingSlider) {
                    applyJudgement(core::HitResult::Great, 0.0f, endPos.x, endPos.y, audio, obj.hitSound);
                } else {
                    applyJudgement(core::HitResult::Miss, 0.0f, endPos.x, endPos.y, audio, obj.hitSound);
                }
            } else if (st.headHit && timeMs >= obj.timeMs) {
                double span = std::max(1.0, obj.sliderDurationMs);
                double elapsed = timeMs - obj.timeMs;
                int leg = static_cast<int>(elapsed / span);
                double prog = (elapsed - leg * span) / span;
                if (leg % 2 == 1) prog = 1.0 - prog;
                auto bpos = sampleSlider(obj, prog);
                auto spos = toScreen(bpos.x, bpos.y);
                float d = std::hypot(ptrX - spos.x, ptrY - spos.y);
                st.holdingSlider = clickHeld && (d <= m_circleRadius * 2.2f);
            }
        } else if (obj.type == beatmap::HitObjectType::Spinner) {
            if (timeMs >= obj.timeMs && timeMs <= obj.endTimeMs) {
                float cx = m_offX + 256.0f * m_scale;
                float cy = m_offY + 192.0f * m_scale;
                float ang = std::atan2(ptrY - cy, ptrX - cx);
                if (st.hasLastAngle && clickHeld) {
                    float da = ang - st.lastPointerAngle;
                    while (da > kPi) da -= 2.0f * kPi;
                    while (da < -kPi) da += 2.0f * kPi;
                    st.spinAngleAccum += std::fabs(da);
                }
                st.lastPointerAngle = ang;
                st.hasLastAngle = true;
                if (clickHeld && input.lastInputSource() == input::InputSource::Buttons) {
                    st.spinAngleAccum += dt * 10.0f;
                }
            } else if (timeMs > obj.endTimeMs) {
                st.judged = true;
                float needed = std::max(6.28f, ((obj.endTimeMs - obj.timeMs) / 1000.0f) * 6.0f);
                float ratio = st.spinAngleAccum / needed;
                auto center = toScreen(256.0f, 192.0f);
                if (ratio >= 0.65f) applyJudgement(core::HitResult::Great, 0.0f, center.x, center.y, audio, obj.hitSound);
                else if (ratio >= 0.35f) applyJudgement(core::HitResult::Ok, 0.0f, center.x, center.y, audio, obj.hitSound);
                else applyJudgement(core::HitResult::Meh, 0.0f, center.x, center.y, audio, obj.hitSound);
            }
        }
    }

    if (allDone && !m_map->hitObjects.empty() && timeMs > m_map->info.lengthMs + 1200.0) {
        m_result.finished = true;
        m_result.passed = true;
        m_result.rank = computeRank(m_result);
    }
}

void StandardMode::render(SDL_Renderer* r,
                          ui::FontManager& fonts,
                          const ui::SharedAssets& assets,
                          const core::SkinManager& skins,
                          double timeMs,
                          const input::InputManager& /*input*/,
                          const core::Config& /*cfg*/) {
    if (!m_map) return;

    // Subtle playfield frame
    ui::OsuDraw::drawRectOutline(r, m_offX, m_offY, 512.0f * m_scale, 384.0f * m_scale, {255, 255, 255, 28});

    // Draw visible objects back-to-front so earliest object is on top
    for (int i = static_cast<int>(m_map->hitObjects.size()) - 1; i >= 0; --i) {
        const auto& obj = m_map->hitObjects[i];
        const auto& st = m_states[i];
        if (st.judged) continue;

        double delta = obj.timeMs - timeMs;
        if (delta > m_preemptMs) continue;

        double alphaD = std::clamp((m_preemptMs - delta) / std::max(1.0, m_fadeInMs), 0.0, 1.0);
        uint8_t a = static_cast<uint8_t>(alphaD * 255.0);
        SDL_Color col = skins.comboColour(obj.comboIndex);

        if (obj.type == beatmap::HitObjectType::Spinner) {
            if (timeMs < obj.timeMs - 300.0 || timeMs > obj.endTimeMs) continue;
            auto center = toScreen(256.0f, 192.0f);
            float total = std::max(1.0f, static_cast<float>(obj.endTimeMs - obj.timeMs));
            float rem = std::clamp(static_cast<float>(obj.endTimeMs - timeMs) / total, 0.0f, 1.0f);
            float spinR = 190.0f * rem + 45.0f;
            SDL_Texture* spTex = skins.spinnerCircle() ? skins.spinnerCircle() : assets.spinnerGlow;
            if (spTex) {
                int sz = static_cast<int>(spinR * 2.2f);
                SDL_Rect dst{static_cast<int>(center.x - sz * 0.5f), static_cast<int>(center.y - sz * 0.5f), sz, sz};
                ui::OsuDraw::drawTextureTinted(r, spTex, dst, core::OsuColour::withAlpha(core::OsuColour::blueLight(), 160));
            }
            ui::OsuDraw::drawCircleOutline(r, center.x, center.y, spinR, 5.0f, core::OsuColour::white());
            fonts.drawTextCentered(core::L("¡GIRA!", "SPIN!"), center.x, center.y, ui::FontSize::Large, core::OsuColour::white(), true);
            continue;
        }

        auto pos = toScreen(obj.x, obj.y);

        // Slider body
        if (obj.type == beatmap::HitObjectType::Slider && obj.curvePoints.size() >= 2) {
            float thickOuter = m_circleRadius * 1.9f;
            float thickInner = m_circleRadius * 1.55f;
            for (size_t k = 0; k + 1 < obj.curvePoints.size(); ++k) {
                auto p0 = toScreen(obj.curvePoints[k].x, obj.curvePoints[k].y);
                auto p1 = toScreen(obj.curvePoints[k + 1].x, obj.curvePoints[k + 1].y);
                ui::OsuDraw::drawThickLine(r, p0.x, p0.y, p1.x, p1.y, thickOuter, core::OsuColour::withAlpha(core::OsuColour::white(), a));
            }
            for (size_t k = 0; k + 1 < obj.curvePoints.size(); ++k) {
                auto p0 = toScreen(obj.curvePoints[k].x, obj.curvePoints[k].y);
                auto p1 = toScreen(obj.curvePoints[k + 1].x, obj.curvePoints[k + 1].y);
                ui::OsuDraw::drawThickLine(r, p0.x, p0.y, p1.x, p1.y, thickInner,
                                           {static_cast<uint8_t>(col.r / 3), static_cast<uint8_t>(col.g / 3), static_cast<uint8_t>(col.b / 3), static_cast<uint8_t>(a * 0.88f)});
            }

            // Follow ball during slider active window
            if (timeMs >= obj.timeMs && timeMs <= obj.endTimeMs) {
                double span = std::max(1.0, obj.sliderDurationMs);
                double elapsed = timeMs - obj.timeMs;
                int leg = static_cast<int>(elapsed / span);
                double prog = (elapsed - leg * span) / span;
                if (leg % 2 == 1) prog = 1.0 - prog;
                auto bp = sampleSlider(obj, prog);
                auto sp = toScreen(bp.x, bp.y);
                if (st.holdingSlider) {
                    ui::OsuDraw::drawCircleOutline(r, sp.x, sp.y, m_circleRadius * 1.6f, 4.0f, core::OsuColour::withAlpha(core::OsuColour::white(), 220));
                }
                ui::OsuDraw::fillCircle(r, sp.x, sp.y, m_circleRadius * 0.82f, col);
                ui::OsuDraw::drawCircleOutline(r, sp.x, sp.y, m_circleRadius * 0.82f, 4.0f, core::OsuColour::white());
            }
        }

        // Draw circle head (hide slider head after headHit)
        if (obj.type == beatmap::HitObjectType::Circle || !st.headHit) {
            int dsz = static_cast<int>(m_circleRadius * 2.1f);
            SDL_Rect dst{static_cast<int>(pos.x - dsz * 0.5f), static_cast<int>(pos.y - dsz * 0.5f), dsz, dsz};
            SDL_Texture* hcTex = skins.hitCircle() ? skins.hitCircle() : assets.disc;
            SDL_Texture* ovTex = skins.hitCircleOverlay() ? skins.hitCircleOverlay() : assets.ringGlow;
            if (hcTex) {
                ui::OsuDraw::drawTextureTinted(r, hcTex, dst, core::OsuColour::withAlpha(col, a));
            } else {
                ui::OsuDraw::fillCircle(r, pos.x, pos.y, m_circleRadius, core::OsuColour::withAlpha(col, a));
            }
            if (ovTex) {
                ui::OsuDraw::drawTextureTinted(r, ovTex, dst, core::OsuColour::withAlpha(core::OsuColour::white(), a));
            } else {
                ui::OsuDraw::drawCircleOutline(r, pos.x, pos.y, m_circleRadius, 4.0f, core::OsuColour::withAlpha(core::OsuColour::white(), a));
            }

            char nb[16];
            snprintf(nb, sizeof(nb), "%d", obj.comboNumber);
            fonts.drawTextCentered(nb, pos.x, pos.y, ui::FontSize::Large, core::OsuColour::withAlpha(core::OsuColour::white(), a), true);

            // Approach circle
            if (delta > 0.0) {
                float frac = static_cast<float>(delta / m_preemptMs);
                float appR = m_circleRadius * (1.0f + frac * 2.4f);
                SDL_Texture* appTex = skins.approachCircle() ? skins.approachCircle() : assets.approachCircle;
                if (appTex) {
                    int asz = static_cast<int>(appR * 2.15f);
                    SDL_Rect adst{static_cast<int>(pos.x - asz * 0.5f), static_cast<int>(pos.y - asz * 0.5f), asz, asz};
                    ui::OsuDraw::drawTextureTinted(r, appTex, adst, core::OsuColour::withAlpha(col, a));
                } else {
                    ui::OsuDraw::drawCircleOutline(r, pos.x, pos.y, appR, 3.0f, core::OsuColour::withAlpha(col, a));
                }
            }
        }
    }

    // Floating judgements
    for (const auto& p : m_popups) {
        float t = p.timer / p.duration;
        uint8_t a = static_cast<uint8_t>((1.0f - t) * 255.0f);
        fonts.drawTextCentered(p.text, p.x, p.y - t * 28.0f, ui::FontSize::Large,
                               core::OsuColour::withAlpha(p.color, a), true);
    }
}

} // namespace osu::gameplay
