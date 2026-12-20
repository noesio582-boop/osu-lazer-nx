#include "ui/SongSelectScreen.hpp"
#include "core/Localization.hpp"
#include "core/OsuColour.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace osu::ui {

void SongSelectScreen::shutdown() {
    if (m_bgTex) {
        SDL_DestroyTexture(m_bgTex);
        m_bgTex = nullptr;
    }
    m_loadedBgPath.clear();
}

void SongSelectScreen::rebuildRows() {
    m_rows.clear();
    for (size_t g = 0; g < m_groups.size(); ++g) {
        const auto& grp = m_groups[g];
        if (grp.libIndices.empty()) continue;
        m_rows.push_back({false, static_cast<int>(g), grp.libIndices[0]});
        if (static_cast<int>(g) == m_expandedGroup) {
            for (int libIdx : grp.libIndices) {
                m_rows.push_back({true, static_cast<int>(g), libIdx});
            }
        }
    }
    if (m_rows.empty()) {
        m_selectedRow = 0;
        m_scrollTarget = 0.0f;
        m_scrollPos = 0.0f;
    } else {
        m_selectedRow = std::clamp(m_selectedRow, 0, static_cast<int>(m_rows.size()) - 1);
        m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, static_cast<float>(m_rows.size() - 1));
    }
}

void SongSelectScreen::refresh(const beatmap::BeatmapLibrary& lib, beatmap::ModeFilter filter, audio::AudioEngine& audio) {
    int prevLibIdx = selectedLibraryIndex();
    std::string prevSetKey;
    if (m_expandedGroup >= 0 && m_expandedGroup < static_cast<int>(m_groups.size())) {
        prevSetKey = m_groups[m_expandedGroup].setKey;
    }

    auto filtered = lib.filteredIndices(filter);
    m_groups.clear();
    std::unordered_map<std::string, int> keyToGroup;

    for (int idx : filtered) {
        const auto& s = lib.all()[idx];
        auto it = keyToGroup.find(s.setKey);
        if (it == keyToGroup.end()) {
            BeatmapGroup g;
            g.setKey = s.setKey;
            g.minStars = s.starRating;
            g.maxStars = s.starRating;
            g.hasStd = (s.mode == beatmap::GameMode::Standard);
            g.hasMania = (s.mode == beatmap::GameMode::Mania);
            g.libIndices.push_back(idx);
            keyToGroup[s.setKey] = static_cast<int>(m_groups.size());
            m_groups.push_back(std::move(g));
        } else {
            auto& g = m_groups[it->second];
            g.libIndices.push_back(idx);
            g.minStars = std::min(g.minStars, s.starRating);
            g.maxStars = std::max(g.maxStars, s.starRating);
            if (s.mode == beatmap::GameMode::Standard) g.hasStd = true;
            if (s.mode == beatmap::GameMode::Mania) g.hasMania = true;
        }
    }

    // Restore expanded group if it still exists
    m_expandedGroup = -1;
    if (!prevSetKey.empty()) {
        for (size_t g = 0; g < m_groups.size(); ++g) {
            if (m_groups[g].setKey == prevSetKey) {
                m_expandedGroup = static_cast<int>(g);
                break;
            }
        }
    }

    rebuildRows();

    if (prevLibIdx >= 0) {
        for (size_t i = 0; i < m_rows.size(); ++i) {
            if (m_rows[i].libIdx == prevLibIdx && (m_rows[i].isDiff || m_expandedGroup != m_rows[i].groupIdx)) {
                m_selectedRow = static_cast<int>(i);
                m_scrollTarget = static_cast<float>(i);
                break;
            }
        }
    }

    m_previewPending = !m_rows.empty();
    m_previewTimer = 0.08f;
    (void)audio;
}

void SongSelectScreen::setFilter(beatmap::ModeFilter filter, const beatmap::BeatmapLibrary& lib, audio::AudioEngine& audio) {
    refresh(lib, filter, audio);
}

int SongSelectScreen::selectedLibraryIndex() const {
    if (m_rows.empty() || m_selectedRow < 0 || m_selectedRow >= static_cast<int>(m_rows.size())) {
        return -1;
    }
    return m_rows[m_selectedRow].libIdx;
}

const beatmap::BeatmapSummary* SongSelectScreen::selectedSummary(const beatmap::BeatmapLibrary& lib) const {
    int idx = selectedLibraryIndex();
    if (idx < 0 || idx >= static_cast<int>(lib.all().size())) return nullptr;
    return &lib.all()[idx];
}

void SongSelectScreen::playPreviewForSelected(const beatmap::BeatmapLibrary& lib, audio::AudioEngine& audio) {
    const auto* s = selectedSummary(lib);
    if (!s || s->audioPath.empty()) return;
    double startSec = (s->previewTimeMs > 0) ? (s->previewTimeMs / 1000.0) : 0.0;
    if (audio.currentMusicPath() != s->audioPath) {
        audio.playMusic(s->audioPath, startSec, true);
    }
}

void SongSelectScreen::loadBgForSelected(SDL_Renderer* r, const beatmap::BeatmapLibrary& lib) {
    const auto* s = selectedSummary(lib);
    std::string want = (s && !s->backgroundPath.empty()) ? s->backgroundPath : "";
    if (want == m_loadedBgPath) return;

    if (m_bgTex) {
        SDL_DestroyTexture(m_bgTex);
        m_bgTex = nullptr;
    }
    m_loadedBgPath = want;
    if (!want.empty()) {
        m_bgTex = IMG_LoadTexture(r, want.c_str());
        if (m_bgTex) SDL_SetTextureBlendMode(m_bgTex, SDL_BLENDMODE_BLEND);
    }
}

SongSelectAction SongSelectScreen::update(float dt,
                                          const input::InputManager& input,
                                          const beatmap::BeatmapLibrary& lib,
                                          audio::AudioEngine& audio,
                                          bool blockedByOverlay) {
    m_scrollPos += (m_scrollTarget - m_scrollPos) * std::min(1.0f, dt * 12.0f);

    if (m_previewPending) {
        m_previewTimer -= dt;
        if (m_previewTimer <= 0.0f) {
            m_previewPending = false;
            playPreviewForSelected(lib, audio);
        }
    }

    if (blockedByOverlay) return SongSelectAction::None;

    uint64_t down = input.buttonsDown();
    uint64_t nav = input.navDown();

    if (down & HidNpadButton_B) {
        if (m_expandedGroup >= 0) {
            int g = m_expandedGroup;
            m_expandedGroup = -1;
            rebuildRows();
            for (size_t i = 0; i < m_rows.size(); ++i) {
                if (m_rows[i].groupIdx == g) {
                    m_selectedRow = static_cast<int>(i);
                    m_scrollTarget = static_cast<float>(i);
                    break;
                }
            }
            audio.playSfx(audio::Sfx::MenuBack);
            return SongSelectAction::None;
        }
        audio.playSfx(audio::Sfx::MenuBack);
        return SongSelectAction::Back;
    }
    if (down & HidNpadButton_X) {
        audio.playSfx(audio::Sfx::UiSelect);
        return SongSelectAction::ImportSd;
    }
    if (down & HidNpadButton_Y) {
        audio.playSfx(audio::Sfx::UiSelect);
        return SongSelectAction::CycleMode;
    }
    if (down & HidNpadButton_Minus) {
        return SongSelectAction::OpenSettings;
    }

    auto selectRow = [&](int r, bool scrollTo = true) {
        if (m_rows.empty()) return;
        int n = static_cast<int>(m_rows.size());
        r = std::clamp(r, 0, n - 1);
        if (r != m_selectedRow) {
            int prevLib = selectedLibraryIndex();
            m_selectedRow = r;
            if (scrollTo) m_scrollTarget = static_cast<float>(r);
            if (selectedLibraryIndex() != prevLib) {
                m_previewPending = true;
                m_previewTimer = 0.22f;
            }
            audio.playSfx(audio::Sfx::SongHover);
        }
    };

    auto activateRow = [&](int rowIdx) -> SongSelectAction {
        if (rowIdx < 0 || rowIdx >= static_cast<int>(m_rows.size())) return SongSelectAction::None;
        const CarouselRow& row = m_rows[rowIdx];
        if (!row.isDiff) {
            const auto& grp = m_groups[row.groupIdx];
            // Single-difficulty songs expand on first click or play directly on second; multi-diff songs toggle expand
            if (m_expandedGroup == row.groupIdx) {
                m_expandedGroup = -1;
                rebuildRows();
                for (size_t i = 0; i < m_rows.size(); ++i) {
                    if (m_rows[i].groupIdx == row.groupIdx) {
                        m_selectedRow = static_cast<int>(i);
                        m_scrollTarget = static_cast<float>(i);
                        break;
                    }
                }
                audio.playSfx(audio::Sfx::MenuBack);
                return SongSelectAction::None;
            }
            if (grp.libIndices.size() == 1) {
                m_expandedGroup = row.groupIdx;
                rebuildRows();
                for (size_t i = 0; i < m_rows.size(); ++i) {
                    if (m_rows[i].isDiff && m_rows[i].groupIdx == row.groupIdx) {
                        m_selectedRow = static_cast<int>(i);
                        m_scrollTarget = static_cast<float>(i);
                        break;
                    }
                }
                audio.playSfx(audio::Sfx::SongHover);
                return SongSelectAction::None;
            }
            m_expandedGroup = row.groupIdx;
            rebuildRows();
            for (size_t i = 0; i < m_rows.size(); ++i) {
                if (m_rows[i].isDiff && m_rows[i].groupIdx == row.groupIdx) {
                    m_selectedRow = static_cast<int>(i);
                    m_scrollTarget = static_cast<float>(i);
                    break;
                }
            }
            m_previewPending = true;
            m_previewTimer = 0.08f;
            audio.playSfx(audio::Sfx::SongHover);
            return SongSelectAction::None;
        }
        audio.playSfx(audio::Sfx::SongConfirm);
        return SongSelectAction::PlaySelected;
    };

    if (!m_rows.empty()) {
        if (nav & HidNpadButton_Down) selectRow((m_selectedRow + 1) % static_cast<int>(m_rows.size()));
        if (nav & HidNpadButton_Up)   selectRow((m_selectedRow - 1 + static_cast<int>(m_rows.size())) % static_cast<int>(m_rows.size()));
        if (nav & HidNpadButton_Right) selectRow(m_selectedRow + 4);
        if (nav & HidNpadButton_Left)  selectRow(m_selectedRow - 4);
    }

    // Mouse wheel scroll
    if (input.mouseWheelY() != 0 && !m_rows.empty()) {
        float maxScroll = std::max(0.0f, static_cast<float>(m_rows.size()) - 1.0f);
        m_scrollTarget = std::clamp(m_scrollTarget - static_cast<float>(input.mouseWheelY()) * 0.9f, 0.0f, maxScroll);
    }

    // Touch / Gyro / Mouse cursor interaction
    float px = input.uiPointerX();
    float py = input.uiPointerY();
    bool tap = input.uiConfirmClick();

    // Carousel drag scroll on touch
    if (input.primaryTouchBegan() && px >= 540.0f && py >= 50.0f && py < 660.0f) {
        m_draggingCarousel = true;
    }
    if (m_draggingCarousel && input.primaryTouchHeld() && std::fabs(input.primaryDragDY()) > 0.1f) {
        m_scrollTarget -= input.primaryDragDY() / 82.0f;
        float maxScroll = std::max(0.0f, static_cast<float>(m_rows.size()) - 1.0f);
        m_scrollTarget = std::clamp(m_scrollTarget, 0.0f, maxScroll);
    }
    if (input.primaryTouchEnded()) {
        m_draggingCarousel = false;
    }

    // Footer buttons hit-test
    float footerY = 664.0f;
    if (tap && py >= footerY) {
        if (px < 170.0f) { audio.playSfx(audio::Sfx::MenuBack); return SongSelectAction::Back; }
        if (px < 360.0f) { audio.playSfx(audio::Sfx::UiSelect); return SongSelectAction::CycleMode; }
        if (px < 560.0f) { audio.playSfx(audio::Sfx::UiSelect); return SongSelectAction::ImportSd; }
        if (px < 760.0f) return SongSelectAction::OpenSettings;
        if (px >= 990.0f && !m_rows.empty()) {
            return activateRow(m_selectedRow);
        }
    }

    // Filter tabs on left panel (y=58..92)
    if (tap && py >= 58.0f && py <= 94.0f && px >= 24.0f && px <= 490.0f) {
        audio.playSfx(audio::Sfx::UiSelect);
        return SongSelectAction::CycleMode;
    }

    // Hover-to-select & direct card tap/click on right carousel
    if (px >= 540.0f && py >= 52.0f && py < 660.0f && !m_rows.empty()) {
        float centerY = 340.0f;
        for (size_t i = 0; i < m_rows.size(); ++i) {
            float delta = static_cast<float>(i) - m_scrollPos;
            if (std::fabs(delta) > 5.0f) continue;
            const auto& row = m_rows[i];
            bool isSel = (static_cast<int>(i) == m_selectedRow);
            float cardH = row.isDiff ? (isSel ? 76.0f : 62.0f) : (isSel ? 88.0f : 72.0f);
            float cy = centerY + delta * 82.0f - cardH * 0.5f;
            float cx = (row.isDiff ? 626.0f : 576.0f) + (isSel ? 0.0f : 26.0f) + std::fabs(delta) * 10.0f;
            float cw = 1280.0f - cx + 28.0f;
            if (OsuDraw::pointInShearedRect(px, py, cx, cy, cw, cardH, 18.0f)) {
                if (input.pointerMoved() && !isSel) {
                    selectRow(static_cast<int>(i), false);
                }
                if (tap) {
                    m_selectedRow = static_cast<int>(i);
                    return activateRow(static_cast<int>(i));
                }
                break;
            }
        }
    }

    if ((down & HidNpadButton_A) && !m_rows.empty()) {
        return activateRow(m_selectedRow);
    }

    return SongSelectAction::None;
}

void SongSelectScreen::render(SDL_Renderer* r,
                              FontManager& fonts,
                              const SharedAssets& assets,
                              const TrianglesBackground& triangles,
                              const beatmap::BeatmapLibrary& lib,
                              const core::ScoreStore& scores,
                              beatmap::ModeFilter filter) {
    loadBgForSelected(r, lib);

    // Background cover + triangles
    SDL_Texture* bg = m_bgTex ? m_bgTex : (assets.menuBg2 ? assets.menuBg2 : assets.menuBg1);
    OsuDraw::drawTextureCover(r, bg, 1280, 720, 155);
    triangles.render(r, 1280, 720, core::OsuColour::blue(), 26);

    // Left mode filter pills
    const char* fLabels[3] = {core::L("TODOS", "ALL"), "osu!", "osu!mania"};
    beatmap::ModeFilter fVals[3] = {beatmap::ModeFilter::All, beatmap::ModeFilter::Standard, beatmap::ModeFilter::Mania};
    float fx = 24.0f;
    for (int i = 0; i < 3; ++i) {
        bool active = (filter == fVals[i]);
        float fw = 112.0f;
        OsuDraw::fillShearedRect(r, fx, 58.0f, fw, 32.0f, 10.0f,
                                 active ? core::OsuColour::pink() : SDL_Color{32, 26, 42, 220});
        fonts.drawTextCentered(fLabels[i], fx + fw * 0.5f + 5.0f, 74.0f, FontSize::Small, core::OsuColour::white(), active);
        fx += fw + 10.0f;
    }
    fonts.drawText(core::L("[Y] Cambiar", "[Y] Switch"), fx + 8.0f, 65.0f, FontSize::Small, core::OsuColour::gray(0.75f), false);

    // Left Beatmap Details Wedge
    const auto* sel = selectedSummary(lib);
    if (sel) {
        OsuDraw::fillShearedRect(r, -20.0f, 106.0f, 540.0f, 174.0f, 26.0f, {16, 14, 24, 228});
        OsuDraw::fillRect(r, 0, 106.0f, 6.0f, 174.0f,
                          sel->mode == beatmap::GameMode::Mania ? core::OsuColour::purple() : core::OsuColour::pink());

        SDL_Texture* modeIcon = (sel->mode == beatmap::GameMode::Mania) ? assets.iconMania : assets.iconOsu;
        if (modeIcon) {
            OsuDraw::drawTextureTinted(r, modeIcon, {24, 122, 34, 34}, core::OsuColour::white());
        }
        OsuDraw::drawStarPill(r, fonts, 68.0f, 126.0f, sel->starRating, 26.0f);
        if (sel->mode == beatmap::GameMode::Mania) {
            char kb[16];
            snprintf(kb, sizeof(kb), "%dK", sel->keyCount);
            OsuDraw::fillRoundedRect(r, 146.0f, 126.0f, 46.0f, 26.0f, 13.0f, core::OsuColour::purpleDark());
            fonts.drawTextCentered(kb, 169.0f, 139.0f, FontSize::Small, core::OsuColour::white(), true);
        }

        fonts.drawTextClipped(sel->title, 24.0f, 162.0f, 465.0f, FontSize::Large, core::OsuColour::white(), true);
        fonts.drawTextClipped(sel->artist, 24.0f, 198.0f, 465.0f, FontSize::Body, core::OsuColour::gray(0.85f), false);
        char mappedBy[192];
        snprintf(mappedBy, sizeof(mappedBy), "[%s]  •  %s %s",
                 sel->version.c_str(), core::L("por", "by"), sel->creator.c_str());
        fonts.drawTextClipped(mappedBy, 24.0f, 232.0f, 465.0f, FontSize::Small, core::OsuColour::pinkLight(), true);

        // Difficulty stats panel
        OsuDraw::fillRoundedRect(r, 24.0f, 296.0f, 480.0f, 198.0f, 12.0f, {18, 15, 26, 224});
        auto drawBar = [&](const char* label, float val, float maxV, float by, SDL_Color col) {
            fonts.drawText(label, 42.0f, by, FontSize::Small, core::OsuColour::gray(0.85f), true);
            float bx = 110.0f;
            float bw = 320.0f;
            OsuDraw::fillRoundedRect(r, bx, by + 4.0f, bw, 10.0f, 5.0f, {48, 42, 62, 255});
            float frac = std::clamp(val / maxV, 0.0f, 1.0f);
            OsuDraw::fillRoundedRect(r, bx, by + 4.0f, bw * frac, 10.0f, 5.0f, col);
            char vb[16];
            snprintf(vb, sizeof(vb), "%.1f", val);
            fonts.drawTextRight(vb, 486.0f, by, FontSize::Small, core::OsuColour::white(), true);
        };

        if (sel->mode == beatmap::GameMode::Mania) {
            drawBar(core::L("TECLAS", "KEYS"), static_cast<float>(sel->keyCount), 9.0f, 314.0f, core::OsuColour::purple());
            drawBar("OD", sel->od, 10.0f, 344.0f, core::OsuColour::blue());
            drawBar("HP", sel->hp, 10.0f, 374.0f, core::OsuColour::pink());
        } else {
            drawBar("CS", sel->cs, 10.0f, 314.0f, core::OsuColour::blue());
            drawBar("AR", sel->ar, 10.0f, 344.0f, core::OsuColour::pink());
            drawBar("OD", sel->od, 10.0f, 374.0f, core::OsuColour::lime());
            drawBar("HP", sel->hp, 10.0f, 404.0f, core::OsuColour::yellow());
        }

        int sec = sel->lengthMs / 1000;
        char meta[128];
        snprintf(meta, sizeof(meta), core::L("BPM: %.0f   |   Duración: %d:%02d   |   Objetos: %d",
                                             "BPM: %.0f   |   Length: %d:%02d   |   Objects: %d"),
                 sel->bpm, sec / 60, sec % 60, sel->objectCount);
        fonts.drawText(meta, 42.0f, 446.0f, FontSize::Small, core::OsuColour::gray(0.9f), false);

        // Local best score card
        core::LocalScore best = scores.getBest(sel->scoreKey);
        OsuDraw::fillRoundedRect(r, 24.0f, 512.0f, 480.0f, 118.0f, 12.0f, {18, 15, 26, 224});
        fonts.drawText(core::L("MEJOR RÉCORD LOCAL", "LOCAL BEST SCORE"), 42.0f, 524.0f, FontSize::Small, core::OsuColour::blueLight(), true);
        if (best.valid) {
            SDL_Color rc = core::OsuColour::forRank(best.rank);
            OsuDraw::fillRoundedRect(r, 42.0f, 554.0f, 64.0f, 60.0f, 10.0f, rc);
            fonts.drawTextCentered(core::OsuColour::rankString(best.rank), 74.0f, 584.0f, FontSize::Large, core::OsuColour::white(), true);
            char sb[64];
            snprintf(sb, sizeof(sb), "%lld pts", static_cast<long long>(best.score));
            fonts.drawText(sb, 124.0f, 554.0f, FontSize::Large, core::OsuColour::white(), true);
            char ab[64];
            snprintf(ab, sizeof(ab), core::L("Precisión: %.2f%%   •   Combo máx: %dx",
                                             "Accuracy: %.2f%%   •   Max Combo: %dx"),
                     best.accuracy, best.maxCombo);
            fonts.drawText(ab, 124.0f, 592.0f, FontSize::Small, core::OsuColour::gray(0.88f), false);
        } else {
            fonts.drawText(core::L("Aún sin puntuación registrada.", "No local score yet."),
                           42.0f, 566.0f, FontSize::Body, core::OsuColour::gray(0.62f), false);
        }
    } else {
        OsuDraw::fillRoundedRect(r, 24.0f, 160.0f, 480.0f, 220.0f, 14.0f, {20, 16, 28, 232});
        fonts.drawText(core::L("No hay mapas en este filtro", "No maps in this filter"), 48.0f, 200.0f, FontSize::Large, core::OsuColour::white(), true);
        fonts.drawText(core::L("Coloca archivos .osz en:", "Place .osz files in:"), 48.0f, 250.0f, FontSize::Body, core::OsuColour::gray(0.85f), false);
        fonts.drawText("sdmc:/osumaps/", 48.0f, 282.0f, FontSize::Medium, core::OsuColour::blueLight(), true);
        fonts.drawText(core::L("y pulsa [X] para importar y borrar los .osz.",
                               "and press [X] to import and delete the .osz files."),
                       48.0f, 322.0f, FontSize::Small, core::OsuColour::gray(0.75f), false);
    }

    // Right BeatmapCarousel (grouped song headers + expanded difficulty rows)
    float centerY = 340.0f;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        float delta = static_cast<float>(i) - m_scrollPos;
        if (std::fabs(delta) > 5.0f) continue;

        const auto& row = m_rows[i];
        const auto& grp = m_groups[row.groupIdx];
        const auto& s = lib.all()[row.libIdx];
        bool isSel = (static_cast<int>(i) == m_selectedRow);
        bool isExpanded = (m_expandedGroup == row.groupIdx);

        float cardH = row.isDiff ? (isSel ? 76.0f : 62.0f) : (isSel ? 88.0f : 72.0f);
        float cy = centerY + delta * 82.0f - cardH * 0.5f;
        float cx = (row.isDiff ? 626.0f : 576.0f) + (isSel ? 0.0f : 26.0f) + std::fabs(delta) * 10.0f;
        float cw = 1280.0f - cx + 28.0f;

        SDL_Color bgCol = row.isDiff
                          ? (isSel ? core::OsuColour::fromHex(0x34244a, 248) : SDL_Color{28, 22, 42, 224})
                          : (isSel ? core::OsuColour::fromHex(0x282138, 248) : SDL_Color{20, 17, 28, 212});
        OsuDraw::fillShearedRect(r, cx, cy, cw, cardH, 18.0f, bgCol);

        SDL_Color accent = (s.mode == beatmap::GameMode::Mania) ? core::OsuColour::purple() : core::OsuColour::pink();
        if (isSel || (!row.isDiff && isExpanded)) {
            OsuDraw::fillShearedRect(r, cx, cy, 10.0f, cardH, 18.0f, accent);
            if (isSel) {
                OsuDraw::drawShearedOutline(r, cx, cy, cw, cardH, 18.0f, core::OsuColour::withAlpha(accent, 235));
            }
        }

        if (!row.isDiff) {
            // Song Group Header Card
            float iconX = cx + 24.0f;
            if (grp.hasStd && assets.iconOsu) {
                OsuDraw::drawTextureTinted(r, assets.iconOsu, {static_cast<int>(iconX), static_cast<int>(cy + (cardH - 26) * 0.5f), 26, 26}, core::OsuColour::white());
                iconX += 28.0f;
            }
            if (grp.hasMania && assets.iconMania) {
                OsuDraw::drawTextureTinted(r, assets.iconMania, {static_cast<int>(iconX), static_cast<int>(cy + (cardH - 26) * 0.5f), 26, 26}, core::OsuColour::white());
                iconX += 28.0f;
            }

            float textX = iconX + 12.0f;
            float textW = 1280.0f - textX - 110.0f;
            fonts.drawTextClipped(s.title, textX, cy + 10.0f, textW, isSel ? FontSize::Medium : FontSize::Body, core::OsuColour::white(), true);
            char sub[128];
            snprintf(sub, sizeof(sub), "%s  •  %zu %s  %s",
                     s.artist.c_str(),
                     grp.libIndices.size(),
                     grp.libIndices.size() == 1 ? core::L("dif.", "diff") : core::L("difs.", "diffs"),
                     isExpanded ? "▼" : "▶");
            fonts.drawTextClipped(sub, textX, cy + (isSel ? 38.0f : 32.0f), textW, FontSize::Small,
                                  isSel ? core::OsuColour::pinkLight() : core::OsuColour::gray(0.78f), false);

            char rangeBuf[40];
            if (std::fabs(grp.maxStars - grp.minStars) < 0.05) {
                snprintf(rangeBuf, sizeof(rangeBuf), "★ %.2f", grp.minStars);
            } else {
                snprintf(rangeBuf, sizeof(rangeBuf), "★ %.1f - %.1f", grp.minStars, grp.maxStars);
            }
            SDL_Color pillBg = core::OsuColour::forStarDifficulty(grp.maxStars);
            SDL_Color pillFg = core::OsuColour::forStarDifficultyText(grp.maxStars);
            float pw = std::max(72.0f, static_cast<float>(fonts.measureWidth(rangeBuf, FontSize::Small, true)) + 16.0f);
            OsuDraw::fillRoundedRect(r, textX, cy + (isSel ? 60.0f : 49.0f), pw, 20.0f, 10.0f, pillBg);
            fonts.drawTextCentered(rangeBuf, textX + pw * 0.5f, cy + (isSel ? 70.0f : 59.0f), FontSize::Small, pillFg, true);
        } else {
            // Nested Difficulty Card
            SDL_Texture* icon = (s.mode == beatmap::GameMode::Mania) ? assets.iconMania : assets.iconOsu;
            if (icon) {
                OsuDraw::drawTextureTinted(r, icon, {static_cast<int>(cx + 22), static_cast<int>(cy + (cardH - 24) * 0.5f), 24, 24},
                                           isSel ? core::OsuColour::white() : core::OsuColour::gray(0.75f));
            }
            float textX = cx + 56.0f;
            float textW = 1280.0f - textX - 110.0f;
            fonts.drawTextClipped("[" + s.version + "]", textX, cy + 8.0f, textW,
                                  isSel ? FontSize::Body : FontSize::Small, core::OsuColour::white(), true);
            OsuDraw::drawStarPill(r, fonts, textX, cy + (isSel ? 38.0f : 31.0f), s.starRating, 20.0f);
            if (s.mode == beatmap::GameMode::Mania) {
                char kb[16];
                snprintf(kb, sizeof(kb), "%dK  •  %d obj", s.keyCount, s.objectCount);
                fonts.drawText(kb, textX + 82.0f, cy + (isSel ? 40.0f : 33.0f), FontSize::Small, core::OsuColour::gray(0.82f), false);
            } else {
                char kb[32];
                snprintf(kb, sizeof(kb), "AR %.1f  •  %d obj", s.ar, s.objectCount);
                fonts.drawText(kb, textX + 82.0f, cy + (isSel ? 40.0f : 33.0f), FontSize::Small, core::OsuColour::gray(0.82f), false);
            }
        }
    }

    // Bottom 56px official sheared osu!lazer footer
    float fy = 664.0f;
    OsuDraw::fillRect(r, 0, fy, 1280.0f, 56.0f, {16, 13, 22, 244});

    auto footBtn = [&](float bx, float bw, const char* label, SDL_Color col) {
        OsuDraw::fillShearedRect(r, bx, fy + 6.0f, bw, 44.0f, 12.0f, col);
        fonts.drawTextCentered(label, bx + bw * 0.5f + 6.0f, fy + 28.0f, FontSize::Small, core::OsuColour::white(), true);
    };

    footBtn(12.0f, 152.0f, core::L("[B] Volver", "[B] Back"), core::OsuColour::fromHex(0x463954));
    footBtn(174.0f, 178.0f, core::L("[Y] Modo", "[Y] Mode"), core::OsuColour::fromHex(0x3a4d66));
    footBtn(362.0f, 190.0f, core::L("[X] Importar SD", "[X] Import SD"), core::OsuColour::fromHex(0x2d6aa3));
    footBtn(562.0f, 186.0f, core::L("[-] Opciones", "[-] Options"), core::OsuColour::purpleDark());
    bool selectedIsDiff = (!m_rows.empty() && m_rows[m_selectedRow].isDiff);
    footBtn(994.0f, 272.0f,
            selectedIsDiff ? core::L("[A]  JUGAR", "[A]  PLAY") : core::L("[A]  ABRIR", "[A]  EXPAND"),
            m_rows.empty() ? core::OsuColour::gray(0.35f) : core::OsuColour::pink());
}

} // namespace osu::ui
