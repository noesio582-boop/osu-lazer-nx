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
#include <vector>

namespace osu::gameplay {

class StandardMode {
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
                const input::InputManager& input,
                const core::Config& cfg);

    const PlayResult& result() const { return m_result; }
    bool k1Held() const { return m_k1Held; }
    bool k2Held() const { return m_k2Held; }

private:
    struct ObjState {
        bool judged = false;
        bool headHit = false;
        bool holdingSlider = false;
        int sliderRepeatsDone = 0;
        float spinAngleAccum = 0.0f;
        float lastPointerAngle = 0.0f;
        bool hasLastAngle = false;
        float fadeOut = 0.0f;
    };

    beatmap::Vec2 toScreen(float ox, float oy) const;
    beatmap::Vec2 sampleSlider(const beatmap::HitObject& obj, double progress01) const;
    void applyJudgement(core::HitResult res, float errMs, float sx, float sy, audio::AudioEngine& audio, int hitSound);

    const beatmap::Beatmap* m_map = nullptr;
    std::vector<ObjState> m_states;
    std::vector<JudgementPopup> m_popups;
    PlayResult m_result;

    float m_scale = 1.640625f;
    float m_offX = 220.0f;
    float m_offY = 45.0f;
    float m_circleRadius = 46.0f;
    double m_preemptMs = 1200.0;
    double m_fadeInMs = 800.0;
    double m_win300 = 50.0;
    double m_win100 = 100.0;
    double m_win50 = 150.0;

    bool m_k1Held = false;
    bool m_k2Held = false;
    double m_lastDrainMs = 0.0;
};

} // namespace osu::gameplay
