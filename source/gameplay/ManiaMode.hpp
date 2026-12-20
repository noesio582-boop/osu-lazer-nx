#pragma once

#include "audio/AudioEngine.hpp"
#include "beatmap/BeatmapData.hpp"
#include "core/Config.hpp"
#include "core/SkinManager.hpp"
#include "gameplay/GameplayCommon.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>
#include <array>
#include <string>
#include <vector>

namespace osu::gameplay {

class ManiaMode {
public:
    void start(const beatmap::Beatmap& map);
    void update(double timeMs, float dt,
                const input::InputManager& input,
                const core::Config& cfg,
                audio::AudioEngine& audio);
    void render(SDL_Renderer* r,
                ui::FontManager& fonts,
                const ui::SharedAssets& assets,
                const core::SkinManager& skins,
                double timeMs,
                const core::Config& cfg);

    const PlayResult& result() const { return m_result; }

private:
    struct NoteState {
        bool headJudged = false;
        bool completed = false;
        bool holding = false;
    };

    SDL_Color laneColor(int lane, int keyCount) const;
    void applyJudgement(core::HitResult res, float errMs, audio::AudioEngine& audio, int hitSound);

    const beatmap::Beatmap* m_map = nullptr;
    std::vector<NoteState> m_states;
    PlayResult m_result;

    int m_keyCount = 4;
    float m_laneW = 86.0f;
    float m_stageX = 468.0f;
    float m_stageW = 344.0f;
    float m_hitY = 588.0f;

    std::array<bool, 10> m_laneHeld{};
    std::array<bool, 10> m_lanePrevHeld{};
    std::array<float, 10> m_laneFlash{};

    std::string m_lastJudgeText;
    SDL_Color m_lastJudgeColor{255, 255, 255, 255};
    float m_judgeTimer = 0.0f;

    double m_wMax = 16.0;
    double m_w300 = 46.0;
    double m_w200 = 79.0;
    double m_w100 = 109.0;
    double m_w50 = 133.0;
    double m_wMiss = 170.0;
};

} // namespace osu::gameplay
