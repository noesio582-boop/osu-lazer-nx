#pragma once

#include "audio/AudioEngine.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>

namespace osu::ui {

enum class MainMenuAction {
    None,
    Play,
    ImportSd,
    OpenSettings,
    Exit
};

class MainMenuScreen {
public:
    void onEnter();
    MainMenuAction update(float dt, const input::InputManager& input, audio::AudioEngine& audio, bool blockedByOverlay);
    void render(SDL_Renderer* r,
                FontManager& fonts,
                const SharedAssets& assets,
                const TrianglesBackground& triangles,
                const input::InputManager& input,
                size_t totalMaps,
                bool gyroEnabled,
                float gyroSens);

private:
    bool m_expanded = false;
    float m_expandAnim = 0.0f;
    float m_beatTime = 0.0f;
    float m_logoScale = 1.0f;
    int m_selectedBtn = 0; // 0=Jugar, 1=Importar, 2=Opciones, 3=Salir
};

} // namespace osu::ui
