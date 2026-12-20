#pragma once

#include "audio/AudioEngine.hpp"
#include "beatmap/BeatmapData.hpp"
#include "core/Config.hpp"
#include "core/SkinManager.hpp"
#include "gameplay/GameplayCommon.hpp"
#include "gameplay/ManiaMode.hpp"
#include "gameplay/StandardMode.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>

namespace osu::gameplay {

enum class GameplayAction {
    None,
    OpenSettings,
    Retry,
    ExitToSelect,
    Finished
};

class GameplayScreen {
public:
    bool start(SDL_Renderer* r,
               const beatmap::BeatmapSummary& summary,
               const core::Config& cfg,
               audio::AudioEngine& audio);
    void shutdown();

    void resumeAudio(audio::AudioEngine& audio);
    void pauseAudio(audio::AudioEngine& audio);

    GameplayAction update(float dt,
                          const input::InputManager& input,
                          const core::Config& cfg,
                          audio::AudioEngine& audio,
                          bool blockedByOverlay);

    void render(SDL_Renderer* r,
                ui::FontManager& fonts,
                const ui::SharedAssets& assets,
                const core::SkinManager& skins,
                const input::InputManager& input,
                const core::Config& cfg,
                const audio::AudioEngine& audio);

    const beatmap::Beatmap& beatmap() const { return m_map; }
    const PlayResult& result() const;
    bool isPaused() const { return m_paused || m_failed; }

private:
    beatmap::Beatmap m_map;
    StandardMode m_std;
    ManiaMode m_mania;
    SDL_Texture* m_bgTex = nullptr;

    bool m_paused = false;
    int m_pauseSel = 0; // 0=Continuar, 1=Reintentar, 2=Opciones, 3=Salir
    bool m_failed = false;
    int m_failSel = 0; // 0=Reintentar, 1=Salir a canciones
    bool m_musicStarted = false;
    double m_lastTimeMs = 0.0;
};

} // namespace osu::gameplay
