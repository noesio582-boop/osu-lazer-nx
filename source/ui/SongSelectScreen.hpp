#pragma once

#include "audio/AudioEngine.hpp"
#include "beatmap/BeatmapLibrary.hpp"
#include "core/ScoreStore.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>
#include <string>
#include <vector>

namespace osu::ui {

enum class SongSelectAction {
    None,
    Back,
    PlaySelected,
    ImportSd,
    OpenSettings,
    CycleMode
};

class SongSelectScreen {
public:
    void shutdown();
    void refresh(const beatmap::BeatmapLibrary& lib, beatmap::ModeFilter filter, audio::AudioEngine& audio);
    void setFilter(beatmap::ModeFilter filter, const beatmap::BeatmapLibrary& lib, audio::AudioEngine& audio);

    int selectedLibraryIndex() const;
    const beatmap::BeatmapSummary* selectedSummary(const beatmap::BeatmapLibrary& lib) const;

    SongSelectAction update(float dt,
                            const input::InputManager& input,
                            const beatmap::BeatmapLibrary& lib,
                            audio::AudioEngine& audio,
                            bool blockedByOverlay);

    void render(SDL_Renderer* r,
                FontManager& fonts,
                const SharedAssets& assets,
                const TrianglesBackground& triangles,
                const beatmap::BeatmapLibrary& lib,
                const core::ScoreStore& scores,
                beatmap::ModeFilter filter);

private:
    struct BeatmapGroup {
        std::string setKey;
        std::vector<int> libIndices;
        double minStars = 0.0;
        double maxStars = 0.0;
        bool hasStd = false;
        bool hasMania = false;
    };

    struct CarouselRow {
        bool isDiff = false;
        int groupIdx = 0;
        int libIdx = -1; // valid when isDiff, or representative index for group header
    };

    void rebuildRows();
    void playPreviewForSelected(const beatmap::BeatmapLibrary& lib, audio::AudioEngine& audio);
    void loadBgForSelected(SDL_Renderer* r, const beatmap::BeatmapLibrary& lib);

    std::vector<BeatmapGroup> m_groups;
    std::vector<CarouselRow> m_rows;
    int m_expandedGroup = -1;
    int m_selectedRow = 0;
    float m_scrollPos = 0.0f;
    float m_scrollTarget = 0.0f;
    float m_previewTimer = 0.0f;
    bool m_previewPending = false;
    bool m_draggingCarousel = false;

    std::string m_loadedBgPath;
    SDL_Texture* m_bgTex = nullptr;
};

} // namespace osu::ui
