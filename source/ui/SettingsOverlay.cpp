#include "ui/SettingsOverlay.hpp"
#include "core/Localization.hpp"
#include "core/OsuColour.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace osu::ui {

namespace {
constexpr float kDrawerW = 680.0f;
constexpr float kSidebarW = 104.0f;
constexpr float kTopY = 44.0f;
constexpr float kContentX = kSidebarW + 24.0f;
constexpr float kContentW = kDrawerW - kSidebarW - 44.0f;
constexpr float kTabH = 58.0f;

const char* tabLabel(int i) {
    switch (static_cast<SettingsTab>(i)) {
        case SettingsTab::Gyro:      return core::L("GIRO", "GYRO");
        case SettingsTab::Mania:     return "MANIA";
        case SettingsTab::Standard:  return "STD";
        case SettingsTab::Skins:     return "SKINS";
        case SettingsTab::Audio:     return core::L("AUDIO", "GEN");
        case SettingsTab::SdMaps:    return core::L("MAPAS", "MAPS");
        case SettingsTab::InputTest: return "TEST";
        default:                     return "";
    }
}

void cycleLanguage(core::Config& cfg, int delta) {
    static constexpr const char* kLangs[3] = {"auto", "es", "en"};
    int cur = 0;
    if (cfg.language == "es") cur = 1;
    else if (cfg.language == "en") cur = 2;
    int next = (cur + delta + 3) % 3;
    cfg.language = kLangs[next];
    core::Localization::applySetting(cfg.language);
    cfg.save();
}

const char* languageDisplayName(const std::string& lang) {
    if (lang == "es") return "Español";
    if (lang == "en") return "English";
    return core::L("Auto (Consola)", "Auto (System)");
}
} // namespace

void SettingsOverlay::open(SettingsTab tab, audio::AudioEngine* audio) {
    m_open = true;
    m_tab = tab;
    m_selectedRow = 0;
    m_capture = CaptureTarget::None;
    if (audio) audio->playSfx(audio::Sfx::DrawerOpen);
}

void SettingsOverlay::close(core::Config& cfg, audio::AudioEngine* audio) {
    if (!m_open) return;
    m_open = false;
    m_capture = CaptureTarget::None;
    cfg.save();
    if (audio) audio->playSfx(audio::Sfx::DrawerClose);
}

void SettingsOverlay::toggle(core::Config& cfg, audio::AudioEngine* audio) {
    if (m_open) close(cfg, audio);
    else open(m_tab, audio);
}

void SettingsOverlay::updateAnimation(float dt) {
    float targetSlide = m_open ? 1.0f : 0.0f;
    m_slideAnim += (targetSlide - m_slideAnim) * std::min(1.0f, dt * 13.0f);
    if (!m_open && m_slideAnim < 0.005f) m_slideAnim = 0.0f;
    if (m_open && m_slideAnim > 0.995f) m_slideAnim = 1.0f;
}

int SettingsOverlay::rowCountForTab(SettingsTab tab, int maniaKC, size_t skinCount) const {
    switch (tab) {
        case SettingsTab::Gyro:      return 6;
        case SettingsTab::Mania:     return 5 + maniaKC;
        case SettingsTab::Standard:  return 5;
        case SettingsTab::Skins:     return 1 + static_cast<int>(skinCount);
        case SettingsTab::Audio:     return 7; // master, music, sfx, offset, bgDim, showFps, language
        case SettingsTab::SdMaps:    return 1;
        case SettingsTab::InputTest: return 1;
        default:                     return 1;
    }
}

void SettingsOverlay::adjustRow(int delta, core::Config& cfg, audio::AudioEngine& audio) {
    if (m_tab == SettingsTab::Gyro) {
        if (m_selectedRow == 0) { cfg.gyroEnabled = !cfg.gyroEnabled; audio.playSfx(cfg.gyroEnabled ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 1) cfg.gyroSensitivity = std::clamp(std::round((cfg.gyroSensitivity + delta * 0.1f) * 10.0f) / 10.0f, 0.2f, 4.0f);
        else if (m_selectedRow == 2) cfg.stickSensitivity = std::clamp(std::round((cfg.stickSensitivity + delta * 0.1f) * 10.0f) / 10.0f, 0.5f, 3.0f);
        else if (m_selectedRow == 3) { cfg.gyroInvertX = !cfg.gyroInvertX; audio.playSfx(cfg.gyroInvertX ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 4) { cfg.gyroInvertY = !cfg.gyroInvertY; audio.playSfx(cfg.gyroInvertY ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 5) { cfg.gyroInMenus = !cfg.gyroInMenus; audio.playSfx(cfg.gyroInMenus ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
    } else if (m_tab == SettingsTab::Mania) {
        if (m_selectedRow == 0) {
            m_maniaKeyCount = std::clamp(m_maniaKeyCount + delta, 4, 8);
            audio.playSfx(audio::Sfx::UiHover);
        } else if (m_selectedRow == 1) {
            cfg.maniaScrollSpeed = std::clamp(cfg.maniaScrollSpeed + delta, 10, 40);
        } else if (m_selectedRow == 2) {
            cfg.maniaUpscroll = !cfg.maniaUpscroll;
            audio.playSfx(cfg.maniaUpscroll ? audio::Sfx::CheckOn : audio::Sfx::CheckOff);
        } else if (m_selectedRow == 3) {
            cfg.touchGameplayMania = !cfg.touchGameplayMania;
            audio.playSfx(cfg.touchGameplayMania ? audio::Sfx::CheckOn : audio::Sfx::CheckOff);
        } else if (m_selectedRow == 4) {
            if (delta < 0) cfg.applyMania4KPresetSplit();
            else cfg.applyMania4KPresetShoulders();
            audio.playSfx(audio::Sfx::UiSelect);
        }
    } else if (m_tab == SettingsTab::Standard) {
        if (m_selectedRow == 2) { cfg.stdFaceButtonsClick = !cfg.stdFaceButtonsClick; audio.playSfx(cfg.stdFaceButtonsClick ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 3) { cfg.touchGameplayStandard = !cfg.touchGameplayStandard; audio.playSfx(cfg.touchGameplayStandard ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 4) cfg.cursorScale = std::clamp(std::round((cfg.cursorScale + delta * 0.1f) * 10.0f) / 10.0f, 0.6f, 1.8f);
    } else if (m_tab == SettingsTab::Audio) {
        if (m_selectedRow == 0) { cfg.masterVolume = std::clamp(cfg.masterVolume + delta * 5, 0, 100); audio.applyVolumes(cfg); }
        else if (m_selectedRow == 1) { cfg.musicVolume = std::clamp(cfg.musicVolume + delta * 5, 0, 100); audio.applyVolumes(cfg); }
        else if (m_selectedRow == 2) { cfg.effectsVolume = std::clamp(cfg.effectsVolume + delta * 5, 0, 100); audio.applyVolumes(cfg); }
        else if (m_selectedRow == 3) cfg.audioOffsetMs = std::clamp(cfg.audioOffsetMs + delta * 5, -150, 150);
        else if (m_selectedRow == 4) cfg.backgroundDim = std::clamp(cfg.backgroundDim + delta * 5, 0, 100);
        else if (m_selectedRow == 5) { cfg.showFps = !cfg.showFps; audio.playSfx(cfg.showFps ? audio::Sfx::CheckOn : audio::Sfx::CheckOff); }
        else if (m_selectedRow == 6) { cycleLanguage(cfg, delta); audio.playSfx(audio::Sfx::UiSelect); }
    }
}

void SettingsOverlay::activateRow(core::Config& cfg, const core::SkinManager& skins, audio::AudioEngine& audio, SettingsAction& action) {
    if (m_tab == SettingsTab::Gyro) {
        if (m_selectedRow == 0 || m_selectedRow == 3 || m_selectedRow == 4 || m_selectedRow == 5) adjustRow(1, cfg, audio);
    } else if (m_tab == SettingsTab::Mania) {
        if (m_selectedRow == 2 || m_selectedRow == 3) {
            adjustRow(1, cfg, audio);
        } else if (m_selectedRow == 4) {
            cfg.applyMania4KPresetShoulders();
            audio.playSfx(audio::Sfx::UiSelect);
        } else if (m_selectedRow >= 5 && m_selectedRow < 5 + m_maniaKeyCount) {
            m_capture = CaptureTarget::ManiaLane;
            m_captureLane = m_selectedRow - 5;
            m_captureDebounce = 0.18f;
            audio.playSfx(audio::Sfx::UiSelect);
        }
    } else if (m_tab == SettingsTab::Standard) {
        if (m_selectedRow == 0) { m_capture = CaptureTarget::StdClick1; m_captureDebounce = 0.18f; audio.playSfx(audio::Sfx::UiSelect); }
        else if (m_selectedRow == 1) { m_capture = CaptureTarget::StdClick2; m_captureDebounce = 0.18f; audio.playSfx(audio::Sfx::UiSelect); }
        else if (m_selectedRow == 2 || m_selectedRow == 3) adjustRow(1, cfg, audio);
    } else if (m_tab == SettingsTab::Skins) {
        if (m_selectedRow == 0) {
            action.requestSkinImport = true;
            audio.playSfx(audio::Sfx::UiSelect);
        } else {
            int sIdx = m_selectedRow - 1;
            if (sIdx >= 0 && sIdx < static_cast<int>(skins.skins().size())) {
                action.applySkinName = skins.skins()[sIdx];
                audio.playSfx(audio::Sfx::CheckOn);
            }
        }
    } else if (m_tab == SettingsTab::Audio) {
        if (m_selectedRow == 5 || m_selectedRow == 6) adjustRow(1, cfg, audio);
    } else if (m_tab == SettingsTab::SdMaps) {
        action.requestMapImport = true;
        audio.playSfx(audio::Sfx::UiSelect);
    }
}

SettingsAction SettingsOverlay::update(float dt,
                                       const input::InputManager& input,
                                       core::Config& cfg,
                                       const core::SkinManager& skins,
                                       audio::AudioEngine& audio,
                                       size_t /*totalLibraryMaps*/) {
    updateAnimation(dt);
    SettingsAction action;
    if (!m_open) return action;

    // Button capture modal for Mania / Standard remapping
    if (m_capture != CaptureTarget::None) {
        m_captureDebounce = std::max(0.0f, m_captureDebounce - dt);
        if (input.buttonsDown() & HidNpadButton_Plus) {
            m_capture = CaptureTarget::None;
            audio.playSfx(audio::Sfx::MenuBack);
            return action;
        }
        if (input.uiConfirmClick() && input.uiPointerY() > 400.0f) {
            m_capture = CaptureTarget::None;
            audio.playSfx(audio::Sfx::MenuBack);
            return action;
        }
        if (m_captureDebounce <= 0.0f) {
            uint64_t btn = input.captureAnyRemappableButton();
            if (btn != 0) {
                if (m_capture == CaptureTarget::ManiaLane) {
                    auto& binds = cfg.maniaBindings[m_maniaKeyCount];
                    if (m_captureLane >= 0 && m_captureLane < static_cast<int>(binds.size())) {
                        uint64_t prev = binds[m_captureLane];
                        for (int i = 0; i < static_cast<int>(binds.size()); ++i) {
                            if (i != m_captureLane && binds[i] == btn) {
                                binds[i] = prev;
                                break;
                            }
                        }
                        binds[m_captureLane] = btn;
                    }
                } else if (m_capture == CaptureTarget::StdClick1) {
                    cfg.stdClick1 = btn;
                } else if (m_capture == CaptureTarget::StdClick2) {
                    cfg.stdClick2 = btn;
                }
                cfg.save();
                m_capture = CaptureTarget::None;
                audio.playSfx(audio::Sfx::CheckOn);
            }
        }
        return action;
    }

    uint64_t down = input.buttonsDown();
    uint64_t nav = input.navDown();

    if (down & (HidNpadButton_B | HidNpadButton_Minus)) {
        close(cfg, &audio);
        return action;
    }

    // Switch categories with L / R
    int tabCount = static_cast<int>(SettingsTab::Count);
    if (down & HidNpadButton_R) {
        m_tab = static_cast<SettingsTab>((static_cast<int>(m_tab) + 1) % tabCount);
        m_selectedRow = 0;
        audio.playSfx(audio::Sfx::UiHover);
    } else if (down & HidNpadButton_L) {
        m_tab = static_cast<SettingsTab>((static_cast<int>(m_tab) + tabCount - 1) % tabCount);
        m_selectedRow = 0;
        audio.playSfx(audio::Sfx::UiHover);
    }

    int rows = rowCountForTab(m_tab, m_maniaKeyCount, skins.skins().size());
    if (nav & HidNpadButton_Down) { m_selectedRow = (m_selectedRow + 1) % rows; audio.playSfx(audio::Sfx::UiHover); }
    if (nav & HidNpadButton_Up)   { m_selectedRow = (m_selectedRow - 1 + rows) % rows; audio.playSfx(audio::Sfx::UiHover); }
    if (nav & HidNpadButton_Left) adjustRow(-1, cfg, audio);
    if (nav & HidNpadButton_Right) adjustRow(1, cfg, audio);

    // Touch / Gyro / Mouse pointer interaction
    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool tap = input.uiConfirmClick();
    bool held = input.primaryTouchHeld() || input.mouseLeftHeld();
    bool pMoved = input.pointerMoved();

    // Clicking outside drawer on right closes drawer
    if (tap && px > kDrawerW && py > kTopY) {
        close(cfg, &audio);
        return action;
    }

    // Sidebar tab taps
    if (tap && px < kSidebarW && py >= kTopY + 56.0f) {
        int idx = static_cast<int>((py - (kTopY + 56.0f)) / kTabH);
        if (idx >= 0 && idx < tabCount) {
            m_tab = static_cast<SettingsTab>(idx);
            m_selectedRow = 0;
            audio.playSfx(audio::Sfx::UiSelect);
        }
    }

    float startY = kTopY + 96.0f;
    float rowH = 54.0f;

    // Hover-to-select rows when moving gyro/mouse/stick pointer inside content area
    if (pMoved && px >= kContentX && px <= kContentX + kContentW && py >= startY) {
        int rHover = -1;
        if (m_tab == SettingsTab::Mania) {
            float laneStartY = startY + 5 * rowH + 6.0f;
            float laneStep = (m_maniaKeyCount >= 7) ? 31.0f : 38.0f;
            if (py < laneStartY) {
                rHover = static_cast<int>((py - startY) / rowH);
            } else {
                int lane = static_cast<int>((py - laneStartY) / laneStep);
                if (lane >= 0 && lane < m_maniaKeyCount) rHover = 5 + lane;
            }
        } else if (m_tab == SettingsTab::Skins) {
            if (py < startY + 56.0f) rHover = 0;
            else if (py >= startY + 72.0f) {
                int si = static_cast<int>((py - (startY + 72.0f)) / 46.0f);
                if (si >= 0 && si < static_cast<int>(skins.skins().size())) rHover = 1 + si;
            }
        } else if (m_tab == SettingsTab::Gyro || m_tab == SettingsTab::Standard || m_tab == SettingsTab::Audio) {
            rHover = static_cast<int>((py - startY) / rowH);
        }
        if (rHover >= 0 && rHover < rows && rHover != m_selectedRow) {
            m_selectedRow = rHover;
        }
    }

    if (down & HidNpadButton_A) activateRow(cfg, skins, audio, action);

    auto handleSliderDrag = [&](int row, float minV, float maxV, float step, float& target) {
        float ry = startY + row * rowH;
        float sx = kContentX + 240.0f;
        float sw = 230.0f;
        if ((held || tap) && px >= sx - 12.0f && px <= sx + sw + 12.0f && py >= ry && py <= ry + rowH) {
            m_selectedRow = row;
            float norm = std::clamp((px - sx) / sw, 0.0f, 1.0f);
            float v = minV + norm * (maxV - minV);
            v = std::round(v / step) * step;
            target = std::clamp(v, minV, maxV);
            return true;
        }
        return false;
    };

    if (m_tab == SettingsTab::Gyro) {
        handleSliderDrag(1, 0.2f, 4.0f, 0.1f, cfg.gyroSensitivity);
        handleSliderDrag(2, 0.5f, 3.0f, 0.1f, cfg.stickSensitivity);
        if (tap && py >= startY && px >= kContentX && px <= kContentX + kContentW) {
            int r = static_cast<int>((py - startY) / rowH);
            if (r == 0 || r == 3 || r == 4 || r == 5) { m_selectedRow = r; adjustRow(1, cfg, audio); }
        }
    } else if (m_tab == SettingsTab::Audio) {
        float mv = static_cast<float>(cfg.masterVolume);
        float musicV = static_cast<float>(cfg.musicVolume);
        float sfxV = static_cast<float>(cfg.effectsVolume);
        float off = static_cast<float>(cfg.audioOffsetMs);
        float dim = static_cast<float>(cfg.backgroundDim);
        if (handleSliderDrag(0, 0.0f, 100.0f, 5.0f, mv)) { cfg.masterVolume = static_cast<int>(mv); audio.applyVolumes(cfg); }
        if (handleSliderDrag(1, 0.0f, 100.0f, 5.0f, musicV)) { cfg.musicVolume = static_cast<int>(musicV); audio.applyVolumes(cfg); }
        if (handleSliderDrag(2, 0.0f, 100.0f, 5.0f, sfxV)) { cfg.effectsVolume = static_cast<int>(sfxV); audio.applyVolumes(cfg); }
        if (handleSliderDrag(3, -150.0f, 150.0f, 5.0f, off)) cfg.audioOffsetMs = static_cast<int>(off);
        if (handleSliderDrag(4, 0.0f, 100.0f, 5.0f, dim)) cfg.backgroundDim = static_cast<int>(dim);
        if (tap && py >= startY && px >= kContentX && px <= kContentX + kContentW) {
            int r = static_cast<int>((py - startY) / rowH);
            if (r == 5 || r == 6) { m_selectedRow = r; adjustRow(1, cfg, audio); }
        }
    } else if (m_tab == SettingsTab::Standard) {
        handleSliderDrag(4, 0.6f, 1.8f, 0.1f, cfg.cursorScale);
        if (tap && py >= startY && px >= kContentX && px <= kContentX + kContentW) {
            int r = static_cast<int>((py - startY) / rowH);
            if (r >= 0 && r <= 3) { m_selectedRow = r; activateRow(cfg, skins, audio, action); }
        }
    } else if (m_tab == SettingsTab::Skins) {
        if (tap && px >= kContentX && px <= kContentX + kContentW) {
            if (py >= startY && py <= startY + 52.0f) {
                action.requestSkinImport = true;
                audio.playSfx(audio::Sfx::UiSelect);
            } else if (py >= startY + 72.0f) {
                int si = static_cast<int>((py - (startY + 72.0f)) / 46.0f);
                if (si >= 0 && si < static_cast<int>(skins.skins().size())) {
                    m_selectedRow = 1 + si;
                    action.applySkinName = skins.skins()[si];
                    audio.playSfx(audio::Sfx::CheckOn);
                }
            }
        }
    } else if (m_tab == SettingsTab::Mania) {
        float spd = static_cast<float>(cfg.maniaScrollSpeed);
        if (handleSliderDrag(1, 10.0f, 40.0f, 1.0f, spd)) cfg.maniaScrollSpeed = static_cast<int>(spd);
        if (tap && px >= kContentX && px <= kContentX + kContentW) {
            if (py >= startY && py < startY + rowH) {
                float bx = kContentX + 180.0f;
                for (int kc = 4; kc <= 8; ++kc) {
                    if (OsuDraw::pointInRect(px, py, bx, startY + 8.0f, 54.0f, 36.0f)) {
                        m_maniaKeyCount = kc;
                        m_selectedRow = 0;
                        audio.playSfx(audio::Sfx::UiSelect);
                        break;
                    }
                    bx += 60.0f;
                }
            } else if (py >= startY + 2 * rowH && py < startY + 3 * rowH) {
                m_selectedRow = 2; adjustRow(1, cfg, audio);
            } else if (py >= startY + 3 * rowH && py < startY + 4 * rowH) {
                m_selectedRow = 3; adjustRow(1, cfg, audio);
            } else if (py >= startY + 4 * rowH && py < startY + 5 * rowH) {
                if (px < kContentX + 310.0f) cfg.applyMania4KPresetSplit();
                else cfg.applyMania4KPresetShoulders();
                m_maniaKeyCount = 4;
                m_selectedRow = 4;
                cfg.save();
                audio.playSfx(audio::Sfx::UiSelect);
            } else {
                float laneStartY = startY + 5 * rowH + 6.0f;
                float laneStep = (m_maniaKeyCount >= 7) ? 31.0f : 38.0f;
                if (py >= laneStartY) {
                    int lane = static_cast<int>((py - laneStartY) / laneStep);
                    if (lane >= 0 && lane < m_maniaKeyCount) {
                        m_selectedRow = 5 + lane;
                        m_capture = CaptureTarget::ManiaLane;
                        m_captureLane = lane;
                        m_captureDebounce = 0.18f;
                        audio.playSfx(audio::Sfx::UiSelect);
                    }
                }
            }
        }
    } else if (m_tab == SettingsTab::SdMaps) {
        if (tap && OsuDraw::pointInRect(px, py, kContentX, 320.0f, 360.0f, 56.0f)) {
            action.requestMapImport = true;
            audio.playSfx(audio::Sfx::UiSelect);
        }
    }

    return action;
}

void SettingsOverlay::render(SDL_Renderer* r,
                             FontManager& fonts,
                             const SharedAssets& /*assets*/,
                             const input::InputManager& input,
                             const core::Config& cfg,
                             const core::SkinManager& skins,
                             size_t totalLibraryMaps) {
    if (m_slideAnim <= 0.01f) return;

    OsuDraw::fillRect(r, 0, kTopY, 1280.0f, 720.0f - kTopY,
                      {8, 6, 12, static_cast<uint8_t>(160 * m_slideAnim)});

    float ox = -kDrawerW * (1.0f - m_slideAnim);
    core::OverlayColourProvider purple(core::OverlayColourScheme::Purple);

    OsuDraw::fillRect(r, ox, kTopY, kDrawerW, 720.0f - kTopY, purple.background5());
    OsuDraw::fillRect(r, ox, kTopY, kSidebarW, 720.0f - kTopY, purple.dark6());
    OsuDraw::fillRect(r, ox + kDrawerW - 3.0f, kTopY, 3.0f, 720.0f - kTopY, core::OsuColour::pink());

    fonts.drawText(core::L("OPCIONES", "OPTIONS"), ox + kContentX, kTopY + 18.0f, FontSize::Large, core::OsuColour::white(), true);
    fonts.drawTextRight(core::L("[L/R] Pestaña  •  [B] Cerrar", "[L/R] Tab  •  [B] Close"),
                        ox + kDrawerW - 22.0f, kTopY + 26.0f, FontSize::Small, purple.light2(), false);
    OsuDraw::fillRect(r, ox + kSidebarW, kTopY + 62.0f, kDrawerW - kSidebarW, 2.0f, purple.dark2());

    for (int i = 0; i < static_cast<int>(SettingsTab::Count); ++i) {
        bool active = (static_cast<int>(m_tab) == i);
        float ty = kTopY + 56.0f + i * kTabH;
        if (active) {
            OsuDraw::fillRect(r, ox, ty, kSidebarW, kTabH - 4.0f, purple.dark3());
            OsuDraw::fillRect(r, ox, ty, 5.0f, kTabH - 4.0f, core::OsuColour::pink());
        }
        fonts.drawTextCentered(tabLabel(i), ox + kSidebarW * 0.5f, ty + (kTabH - 4.0f) * 0.5f,
                               FontSize::Small, active ? core::OsuColour::white() : purple.light4(), active);
    }

    float startY = kTopY + 96.0f;
    float rowH = 54.0f;
    auto drawRowBg = [&](int row, float y, float h) {
        if (m_selectedRow == row) {
            OsuDraw::fillRoundedRect(r, ox + kContentX - 10.0f, y, kContentW + 20.0f, h - 4.0f, 8.0f, purple.dark3());
            OsuDraw::fillRect(r, ox + kContentX - 10.0f, y + 6.0f, 4.0f, h - 16.0f, core::OsuColour::pink());
        }
    };
    auto drawToggleRow = [&](int row, const char* label, bool val) {
        float y = startY + row * rowH;
        drawRowBg(row, y, rowH);
        fonts.drawText(label, ox + kContentX, y + 14.0f, FontSize::Body, core::OsuColour::white(), false);
        OsuDraw::drawToggle(r, ox + kContentX + kContentW - 64.0f, y + 11.0f, 56.0f, 28.0f, val, core::OsuColour::pink());
    };
    auto drawSliderRow = [&](int row, const char* label, float val, float minV, float maxV, const char* valText) {
        float y = startY + row * rowH;
        drawRowBg(row, y, rowH);
        fonts.drawText(label, ox + kContentX, y + 14.0f, FontSize::Body, core::OsuColour::white(), false);
        float norm = (val - minV) / (maxV - minV);
        OsuDraw::drawSlider(r, ox + kContentX + 240.0f, y + 10.0f, 230.0f, 30.0f, norm, core::OsuColour::pink(), m_selectedRow == row);
        fonts.drawTextRight(valText, ox + kContentX + kContentW, y + 14.0f, FontSize::Small, core::OsuColour::blueLight(), true);
    };

    char buf[96];
    if (m_tab == SettingsTab::Gyro) {
        drawToggleRow(0, core::L("Controles de movimiento (Giro)", "Motion controls (Gyro)"), cfg.gyroEnabled);
        snprintf(buf, sizeof(buf), "%.1fx", cfg.gyroSensitivity);
        drawSliderRow(1, core::L("Sensibilidad giroscopio", "Gyroscope sensitivity"), cfg.gyroSensitivity, 0.2f, 4.0f, buf);
        snprintf(buf, sizeof(buf), "%.1fx", cfg.stickSensitivity);
        drawSliderRow(2, core::L("Sensibilidad sticks", "Stick sensitivity"), cfg.stickSensitivity, 0.5f, 3.0f, buf);
        drawToggleRow(3, core::L("Invertir eje X (horizontal)", "Invert X axis (horizontal)"), cfg.gyroInvertX);
        drawToggleRow(4, core::L("Invertir eje Y (vertical)", "Invert Y axis (vertical)"), cfg.gyroInvertY);
        drawToggleRow(5, core::L("Usar giroscopio en menús", "Use gyroscope in menus"), cfg.gyroInMenus);

        float boxY = startY + 6 * rowH + 14.0f;
        float boxH = 175.0f;
        OsuDraw::fillRoundedRect(r, ox + kContentX, boxY, kContentW, boxH, 10.0f, purple.dark6());
        OsuDraw::drawRoundedOutline(r, ox + kContentX, boxY, kContentW, boxH, 10.0f,
                                    input.gyroConnected() ? core::OsuColour::blue() : core::OsuColour::gray(0.4f));
        fonts.drawText(input.gyroConnected()
                           ? core::L("SixAxis CONECTADO — Pulsa [R3] (stick der.) para recentrar",
                                     "SixAxis CONNECTED — Press [R3] (right stick) to recenter")
                           : core::L("SixAxis esperando sensor...", "SixAxis waiting for sensor..."),
                       ox + kContentX + 14.0f, boxY + 12.0f, FontSize::Small,
                       input.gyroConnected() ? core::OsuColour::lime() : core::OsuColour::yellow(), true);

        float mx = ox + kContentX + 16.0f;
        float my = boxY + 42.0f;
        float mw = 216.0f;
        float mh = 121.0f;
        OsuDraw::fillRect(r, mx, my, mw, mh, {14, 12, 20, 255});
        OsuDraw::drawRectOutline(r, mx, my, mw, mh, purple.light4());
        float dotX = mx + (input.cursorX() / 1280.0f) * mw;
        float dotY = my + (input.cursorY() / 720.0f) * mh;
        OsuDraw::fillCircle(r, mx + mw * 0.5f, my + mh * 0.5f, 3.0f, core::OsuColour::gray(0.4f));
        OsuDraw::fillCircle(r, dotX, dotY, 6.0f, core::OsuColour::pink());

        snprintf(buf, sizeof(buf), "Angular X: %+.3f  Y: %+.3f  Z: %+.3f",
                 input.gyroAngVelX(), input.gyroAngVelY(), input.gyroAngVelZ());
        fonts.drawText(buf, mx + mw + 18.0f, my + 8.0f, FontSize::Small, core::OsuColour::white(), false);
        snprintf(buf, sizeof(buf), core::L("Cursor: (%.0f, %.0f)  Muestras: %d",
                                           "Cursor: (%.0f, %.0f)  Samples: %d"),
                 input.cursorX(), input.cursorY(), input.gyroSamplesThisFrame());
        fonts.drawText(buf, mx + mw + 18.0f, my + 38.0f, FontSize::Small, core::OsuColour::blueLight(), false);
        fonts.drawText(core::L("Mueve el mando o usa stick der./mouse", "Move controller, R-stick or mouse"),
                       mx + mw + 18.0f, my + 74.0f, FontSize::Small, core::OsuColour::gray(0.75f), false);
        fonts.drawText(core::L("Pulsa [R3] para centrar aquí.", "Press [R3] to recenter here."),
                       mx + mw + 18.0f, my + 96.0f, FontSize::Small, core::OsuColour::pinkLight(), true);
    } else if (m_tab == SettingsTab::Mania) {
        drawRowBg(0, startY, rowH);
        fonts.drawText(core::L("Modo de teclas", "Key count"), ox + kContentX, startY + 14.0f, FontSize::Body, core::OsuColour::white(), false);
        float bx = ox + kContentX + 180.0f;
        for (int kc = 4; kc <= 8; ++kc) {
            bool act = (kc == m_maniaKeyCount);
            char kl[8];
            snprintf(kl, sizeof(kl), "%dK", kc);
            OsuDraw::fillRoundedRect(r, bx, startY + 8.0f, 54.0f, 36.0f, 8.0f,
                                     act ? core::OsuColour::pink() : purple.dark2());
            fonts.drawTextCentered(kl, bx + 27.0f, startY + 26.0f, FontSize::Small, core::OsuColour::white(), act);
            bx += 60.0f;
        }
        snprintf(buf, sizeof(buf), "%d", cfg.maniaScrollSpeed);
        drawSliderRow(1, core::L("Velocidad de scroll", "Scroll speed"), static_cast<float>(cfg.maniaScrollSpeed), 10.0f, 40.0f, buf);
        drawToggleRow(2, core::L("Upscroll (subir notas)", "Upscroll"), cfg.maniaUpscroll);
        drawToggleRow(3, core::L("Carriles táctiles (multi-touch)", "Touch lanes (multi-touch)"), cfg.touchGameplayMania);

        float py = startY + 4 * rowH;
        drawRowBg(4, py, rowH);
        OsuDraw::fillRoundedRect(r, ox + kContentX, py + 8.0f, 246.0f, 34.0f, 8.0f, purple.dark2());
        fonts.drawTextCentered(core::L("4K: Izq / Arr / Y / A", "4K: Left / Up / Y / A"), ox + kContentX + 123.0f, py + 25.0f, FontSize::Small, core::OsuColour::white(), true);
        OsuDraw::fillRoundedRect(r, ox + kContentX + 260.0f, py + 8.0f, 256.0f, 34.0f, 8.0f, purple.dark2());
        fonts.drawTextCentered("4K: ZL / L / R / ZR", ox + kContentX + 388.0f, py + 25.0f, FontSize::Small, core::OsuColour::white(), true);

        float laneY = startY + 5 * rowH + 6.0f;
        float laneStep = (m_maniaKeyCount >= 7) ? 31.0f : 38.0f;
        const auto& binds = cfg.maniaBindings[m_maniaKeyCount];
        for (int i = 0; i < m_maniaKeyCount; ++i) {
            int rowIdx = 5 + i;
            drawRowBg(rowIdx, laneY, laneStep);
            snprintf(buf, sizeof(buf), core::L("Carril %d", "Lane %d"), i + 1);
            fonts.drawText(buf, ox + kContentX + 8.0f, laneY + (laneStep - 20.0f) * 0.5f, FontSize::Small, core::OsuColour::white(), true);
            uint64_t b = (i < static_cast<int>(binds.size())) ? binds[i] : 0;
            OsuDraw::fillRoundedRect(r, ox + kContentX + kContentW - 140.0f, laneY + 3.0f, 130.0f, laneStep - 7.0f, 12.0f,
                                     m_selectedRow == rowIdx ? core::OsuColour::pink() : core::OsuColour::blueDark());
            fonts.drawTextCentered(core::Config::buttonName(b), ox + kContentX + kContentW - 75.0f, laneY + laneStep * 0.5f - 1.0f,
                                   FontSize::Small, core::OsuColour::white(), true);
            laneY += laneStep;
        }
        fonts.drawText(core::L("Pulsa [A] o toca un carril  •  USB KB: D/F/J/K (4K)",
                               "Press [A] or tap a lane  •  USB KB: D/F/J/K (4K)"),
                       ox + kContentX, 688.0f, FontSize::Small, purple.light2(), false);
    } else if (m_tab == SettingsTab::Standard) {
        auto drawBind = [&](int row, const char* label, uint64_t btn) {
            float y = startY + row * rowH;
            drawRowBg(row, y, rowH);
            fonts.drawText(label, ox + kContentX, y + 14.0f, FontSize::Body, core::OsuColour::white(), false);
            OsuDraw::fillRoundedRect(r, ox + kContentX + kContentW - 140.0f, y + 10.0f, 130.0f, 32.0f, 16.0f,
                                     m_selectedRow == row ? core::OsuColour::pink() : core::OsuColour::blueDark());
            fonts.drawTextCentered(core::Config::buttonName(btn), ox + kContentX + kContentW - 75.0f, y + 26.0f,
                                   FontSize::Small, core::OsuColour::white(), true);
        };
        drawBind(0, core::L("Clic primario (Standard)", "Primary click (Standard)"), cfg.stdClick1);
        drawBind(1, core::L("Clic secundario (Standard)", "Secondary click (Standard)"), cfg.stdClick2);
        drawToggleRow(2, core::L("Botones A/X también hacen clic", "A/X buttons also click"), cfg.stdFaceButtonsClick);
        drawToggleRow(3, core::L("Pantalla táctil en Standard", "Touchscreen in Standard"), cfg.touchGameplayStandard);
        snprintf(buf, sizeof(buf), "%.1fx", cfg.cursorScale);
        drawSliderRow(4, core::L("Tamaño del cursor", "Cursor scale"), cfg.cursorScale, 0.6f, 1.8f, buf);
        fonts.drawText(core::L("Mouse USB y teclas Z/X activos automáticamente",
                               "USB Mouse & Z/X keys work automatically"),
                       ox + kContentX, startY + 5 * rowH + 22.0f, FontSize::Small, core::OsuColour::blueLight(), false);
    } else if (m_tab == SettingsTab::Skins) {
        drawRowBg(0, startY, 56.0f);
        OsuDraw::fillRoundedRect(r, ox + kContentX, startY + 6.0f, 380.0f, 40.0f, 10.0f, core::OsuColour::blue());
        fonts.drawTextCentered(core::L("IMPORTAR SKINS (.osk en sdmc:/osuskins)",
                                       "IMPORT SKINS (.osk in sdmc:/osuskins)"),
                               ox + kContentX + 190.0f, startY + 26.0f, FontSize::Small, core::OsuColour::white(), true);

        float sy = startY + 72.0f;
        for (size_t i = 0; i < skins.skins().size() && i < 10; ++i) {
            int rowIdx = 1 + static_cast<int>(i);
            const std::string& name = skins.skins()[i];
            bool active = (name == skins.activeSkin());
            drawRowBg(rowIdx, sy, 46.0f);
            fonts.drawTextClipped(name, ox + kContentX + 12.0f, sy + 10.0f, kContentW - 140.0f,
                                  FontSize::Body, active ? core::OsuColour::pinkLight() : core::OsuColour::white(), active);
            if (active) {
                OsuDraw::fillRoundedRect(r, ox + kContentX + kContentW - 110.0f, sy + 8.0f, 96.0f, 26.0f, 13.0f, core::OsuColour::pink());
                fonts.drawTextCentered(core::L("ACTIVA", "ACTIVE"), ox + kContentX + kContentW - 62.0f, sy + 21.0f, FontSize::Small, core::OsuColour::white(), true);
            }
            sy += 46.0f;
        }
        if (skins.skins().size() == 1) {
            fonts.drawText(core::L("Coloca archivos .osk o carpetas en sdmc:/osuskins/",
                                   "Place .osk files or folders in sdmc:/osuskins/"),
                           ox + kContentX, sy + 20.0f, FontSize::Small, core::OsuColour::gray(0.75f), false);
            fonts.drawText(core::L("(También importa .osk desde sdmc:/osumaps/)",
                                   "(Also imports .osk from sdmc:/osumaps/)"),
                           ox + kContentX, sy + 44.0f, FontSize::Small, core::OsuColour::gray(0.65f), false);
        }
    } else if (m_tab == SettingsTab::Audio) {
        snprintf(buf, sizeof(buf), "%d%%", cfg.masterVolume);
        drawSliderRow(0, core::L("Volumen maestro", "Master volume"), static_cast<float>(cfg.masterVolume), 0.0f, 100.0f, buf);
        snprintf(buf, sizeof(buf), "%d%%", cfg.musicVolume);
        drawSliderRow(1, core::L("Volumen música", "Music volume"), static_cast<float>(cfg.musicVolume), 0.0f, 100.0f, buf);
        snprintf(buf, sizeof(buf), "%d%%", cfg.effectsVolume);
        drawSliderRow(2, core::L("Volumen efectos", "Effects volume"), static_cast<float>(cfg.effectsVolume), 0.0f, 100.0f, buf);
        snprintf(buf, sizeof(buf), "%+d ms", cfg.audioOffsetMs);
        drawSliderRow(3, core::L("Offset de audio", "Audio offset"), static_cast<float>(cfg.audioOffsetMs), -150.0f, 150.0f, buf);
        snprintf(buf, sizeof(buf), "%d%%", cfg.backgroundDim);
        drawSliderRow(4, core::L("Oscurecer fondo", "Background dim"), static_cast<float>(cfg.backgroundDim), 0.0f, 100.0f, buf);
        drawToggleRow(5, core::L("Mostrar FPS", "Show FPS"), cfg.showFps);

        // Row 6: Language selector
        float ly = startY + 6 * rowH;
        drawRowBg(6, ly, rowH);
        fonts.drawText(core::L("Idioma / Language", "Language"), ox + kContentX, ly + 14.0f, FontSize::Body, core::OsuColour::white(), false);
        OsuDraw::fillRoundedRect(r, ox + kContentX + kContentW - 186.0f, ly + 9.0f, 178.0f, 34.0f, 17.0f,
                                 m_selectedRow == 6 ? core::OsuColour::pink() : purple.dark2());
        fonts.drawTextCentered(languageDisplayName(cfg.language), ox + kContentX + kContentW - 97.0f, ly + 26.0f,
                               FontSize::Small, core::OsuColour::white(), true);
    } else if (m_tab == SettingsTab::SdMaps) {
        OsuDraw::fillRoundedRect(r, ox + kContentX, startY + 6.0f, kContentW, 148.0f, 12.0f, purple.dark6());
        fonts.drawText(core::L("IMPORTACIÓN AUTOMÁTICA DE MAPAS", "AUTOMATIC MAP IMPORTER"),
                       ox + kContentX + 18.0f, startY + 24.0f, FontSize::Medium, core::OsuColour::blueLight(), true);
        fonts.drawText(core::L("Carpeta de entrada:  sdmc:/osumaps/", "Inbox folder:  sdmc:/osumaps/"),
                       ox + kContentX + 18.0f, startY + 62.0f, FontSize::Body, core::OsuColour::white(), false);
        fonts.drawText(core::L("Biblioteca interna:  sdmc:/switch/osu-lazer-nx/songs/", "Library folder:  sdmc:/switch/osu-lazer-nx/songs/"),
                       ox + kContentX + 18.0f, startY + 92.0f, FontSize::Small, core::OsuColour::gray(0.8f), false);
        fonts.drawText(core::L("Tras importar cada .osz o carpeta, se borra de osumaps.",
                               "After importing each .osz or folder, it is deleted from osumaps."),
                       ox + kContentX + 18.0f, startY + 120.0f, FontSize::Small, core::OsuColour::pinkLight(), true);

        OsuDraw::fillRoundedRect(r, ox + kContentX, 320.0f, 360.0f, 56.0f, 14.0f, core::OsuColour::pink());
        fonts.drawTextCentered(core::L("IMPORTAR AHORA DESDE SD", "IMPORT NOW FROM SD"),
                               ox + kContentX + 180.0f, 348.0f, FontSize::Body, core::OsuColour::white(), true);

        snprintf(buf, sizeof(buf), core::L("Dificultades jugables en biblioteca: %zu", "Playable difficulties in library: %zu"), totalLibraryMaps);
        fonts.drawText(buf, ox + kContentX, 404.0f, FontSize::Body, core::OsuColour::lime(), true);
    } else if (m_tab == SettingsTab::InputTest) {
        fonts.drawText(core::L("VERIFICACIÓN EN VIVO: BOTONES, STICKS, TOUCH, GIRO, KB/MOUSE",
                               "LIVE TEST: BUTTONS, STICKS, TOUCH, GYRO, KB/MOUSE"),
                       ox + kContentX, startY, FontSize::Small, core::OsuColour::blueLight(), true);

        static constexpr uint64_t kBtns[14] = {
            HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y,
            HidNpadButton_L, HidNpadButton_R, HidNpadButton_ZL, HidNpadButton_ZR,
            HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Right, HidNpadButton_Down,
            HidNpadButton_StickL, HidNpadButton_StickR
        };
        for (int i = 0; i < 14; ++i) {
            int col = i % 7;
            int row = i / 7;
            bool held = input.isPressed(kBtns[i]);
            float bx = ox + kContentX + col * 74.0f;
            float by = startY + 34.0f + row * 48.0f;
            OsuDraw::fillRoundedRect(r, bx, by, 66.0f, 38.0f, 8.0f,
                                     held ? core::OsuColour::pink() : purple.dark4());
            fonts.drawTextCentered(core::Config::buttonName(kBtns[i]), bx + 33.0f, by + 19.0f,
                                   FontSize::Small, core::OsuColour::white(), held);
        }

        auto drawStick = [&](float cx, float cy, float sx, float sy, const char* lbl) {
            OsuDraw::fillCircle(r, cx, cy, 52.0f, purple.dark6());
            OsuDraw::drawCircleOutline(r, cx, cy, 52.0f, 2.0f, purple.light3());
            OsuDraw::fillCircle(r, cx + sx * 38.0f, cy + sy * 38.0f, 11.0f, core::OsuColour::blue());
            fonts.drawTextCentered(lbl, cx, cy + 68.0f, FontSize::Small, core::OsuColour::white(), true);
            snprintf(buf, sizeof(buf), "%+.2f, %+.2f", sx, sy);
            fonts.drawTextCentered(buf, cx, cy + 88.0f, FontSize::Small, core::OsuColour::gray(0.8f), false);
        };
        drawStick(ox + kContentX + 100.0f, startY + 202.0f, input.leftStickX(), input.leftStickY(), core::L("STICK IZQ", "L-STICK"));
        drawStick(ox + kContentX + 280.0f, startY + 202.0f, input.rightStickX(), input.rightStickY(), core::L("STICK DER [R3]", "R-STICK [R3]"));

        snprintf(buf, sizeof(buf), core::L("Dedos táctiles: %d", "Touch fingers: %d"), input.activeFingerCount());
        fonts.drawText(buf, ox + kContentX, startY + 320.0f, FontSize::Body, core::OsuColour::pinkLight(), true);
        snprintf(buf, sizeof(buf), core::L("Giro: %s  (%.3f, %.3f, %.3f)", "Gyro: %s  (%.3f, %.3f, %.3f)"),
                 input.gyroConnected() ? "ON" : "OFF",
                 input.gyroAngVelX(), input.gyroAngVelY(), input.gyroAngVelZ());
        fonts.drawText(buf, ox + kContentX, startY + 352.0f, FontSize::Small, core::OsuColour::lime(), false);
        snprintf(buf, sizeof(buf), "USB Mouse: %s  (dx=%d dy=%d w=%d L=%d R=%d)",
                 input.mouseConnected() ? "ON" : "OFF",
                 input.mouseDeltaX(), input.mouseDeltaY(), input.mouseWheelY(),
                 input.mouseLeftHeld() ? 1 : 0, input.mouseRightHeld() ? 1 : 0);
        fonts.drawText(buf, ox + kContentX, startY + 382.0f, FontSize::Small, core::OsuColour::blueLight(), false);
        snprintf(buf, sizeof(buf), core::L("USB Teclado: %s  (teclas activas: %d)", "USB Keyboard: %s  (active keys: %d)"),
                 input.keyboardConnected() ? "ON" : "OFF", input.activeKeyCount());
        fonts.drawText(buf, ox + kContentX, startY + 412.0f, FontSize::Small, core::OsuColour::purpleLight(), false);
        snprintf(buf, sizeof(buf), core::L("Cursor: (%.0f, %.0f)  •  Fuente: %s", "Cursor: (%.0f, %.0f)  •  Source: %s"),
                 input.cursorX(), input.cursorY(), input.lastInputSourceName());
        fonts.drawText(buf, ox + kContentX, startY + 442.0f, FontSize::Small, core::OsuColour::white(), false);

        for (const auto& f : input.fingers()) {
            if (!f.active || f.ended) continue;
            OsuDraw::drawCircleOutline(r, f.x, f.y, 34.0f, 3.0f, core::OsuColour::pink());
            OsuDraw::fillCircle(r, f.x, f.y, 8.0f, core::OsuColour::white());
            snprintf(buf, sizeof(buf), "#%u (%.0f,%.0f)", f.id, f.x, f.y);
            fonts.drawText(buf, f.x + 24.0f, f.y - 24.0f, FontSize::Small, core::OsuColour::white(), true);
        }
    }

    if (m_capture != CaptureTarget::None) {
        OsuDraw::fillRect(r, 0, 0, 1280.0f, 720.0f, {0, 0, 0, 185});
        OsuDraw::fillRoundedRect(r, 340.0f, 230.0f, 600.0f, 250.0f, 16.0f, purple.dark5());
        OsuDraw::drawRoundedOutline(r, 340.0f, 230.0f, 600.0f, 250.0f, 16.0f, core::OsuColour::pink());
        if (m_capture == CaptureTarget::ManiaLane) {
            snprintf(buf, sizeof(buf), core::L("ASIGNAR BOTÓN — CARRIL %d (%dK)", "BIND BUTTON — LANE %d (%dK)"),
                     m_captureLane + 1, m_maniaKeyCount);
        } else if (m_capture == CaptureTarget::StdClick1) {
            snprintf(buf, sizeof(buf), "%s", core::L("ASIGNAR CLIC PRIMARIO (STANDARD)", "BIND PRIMARY CLICK (STANDARD)"));
        } else {
            snprintf(buf, sizeof(buf), "%s", core::L("ASIGNAR CLIC SECUNDARIO (STANDARD)", "BIND SECONDARY CLICK (STANDARD)"));
        }
        fonts.drawTextCentered(buf, 640.0f, 290.0f, FontSize::Large, core::OsuColour::white(), true);
        fonts.drawTextCentered(core::L("Pulsa cualquier botón del mando Switch...", "Press any Switch controller button..."),
                               640.0f, 355.0f, FontSize::Medium, core::OsuColour::pinkLight(), false);
        OsuDraw::fillRoundedRect(r, 520.0f, 405.0f, 240.0f, 44.0f, 10.0f, purple.dark2());
        fonts.drawTextCentered(core::L("[+] o toca aquí: Cancelar", "[+] or tap here: Cancel"),
                               640.0f, 427.0f, FontSize::Small, core::OsuColour::white(), true);
    }
}

} // namespace osu::ui
