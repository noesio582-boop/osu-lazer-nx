#pragma once

#include "beatmap/BeatmapLibrary.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>
#include <string>

namespace osu::ui {

enum class ToolbarAction {
    None,
    ToggleSettings,
    SelectStandard,
    SelectMania,
    ImportSd,
    ToggleMusic
};

class Toolbar {
public:
    static constexpr float kHeight = 44.0f;

    ToolbarAction updateAndRender(SDL_Renderer* r,
                                  FontManager& fonts,
                                  const SharedAssets& assets,
                                  const input::InputManager& input,
                                  beatmap::ModeFilter activeMode,
                                  bool settingsOpen,
                                  bool musicPlaying,
                                  const std::string& nowPlayingTitle,
                                  bool showFps,
                                  float fps);
};

} // namespace osu::ui
