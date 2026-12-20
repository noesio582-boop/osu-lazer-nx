#pragma once

#include "audio/AudioEngine.hpp"
#include "beatmap/BeatmapData.hpp"
#include "core/ScoreStore.hpp"
#include "gameplay/GameplayCommon.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>

namespace osu::gameplay {

enum class ResultsAction {
    None,
    Retry,
    BackToSelect
};

class ResultsScreen {
public:
    void setResults(const beatmap::BeatmapSummary& summary,
                    const PlayResult& result,
                    core::ScoreStore& scores,
                    audio::AudioEngine& audio);
    void shutdown();

    ResultsAction update(float dt, const input::InputManager& input, audio::AudioEngine& audio);
    void render(SDL_Renderer* r,
                ui::FontManager& fonts,
                const ui::SharedAssets& assets,
                const ui::TrianglesBackground& triangles);

private:
    beatmap::BeatmapSummary m_summary;
    PlayResult m_result;
    bool m_isNewBest = false;
    int m_sel = 0; // 0=Retry, 1=Back
    SDL_Texture* m_bgTex = nullptr;
};

} // namespace osu::gameplay
