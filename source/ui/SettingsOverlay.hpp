#pragma once

#include "audio/AudioEngine.hpp"
#include "core/Config.hpp"
#include "core/SkinManager.hpp"
#include "input/InputManager.hpp"
#include "ui/FontManager.hpp"
#include "ui/OsuDraw.hpp"

#include <SDL.h>

namespace osu::ui {

enum class SettingsTab : int {
    Gyro = 0,
    Mania = 1,
    Standard = 2,
    Skins = 3,
    Audio = 4,
    SdMaps = 5,
    InputTest = 6,
    Count = 7
};

struct SettingsAction {
    bool requestMapImport = false;
    bool requestSkinImport = false;
    std::string applySkinName;
};

class SettingsOverlay {
public:
    bool isOpen() const { return m_open; }
    void open(SettingsTab tab = SettingsTab::Gyro, audio::AudioEngine* audio = nullptr);
    void close(core::Config& cfg, audio::AudioEngine* audio = nullptr);
    void toggle(core::Config& cfg, audio::AudioEngine* audio = nullptr);
    void updateAnimation(float dt);

    SettingsAction update(float dt,
                          const input::InputManager& input,
                          core::Config& cfg,
                          const core::SkinManager& skins,
                          audio::AudioEngine& audio,
                          size_t totalLibraryMaps);

    void render(SDL_Renderer* r,
                FontManager& fonts,
                const SharedAssets& assets,
                const input::InputManager& input,
                const core::Config& cfg,
                const core::SkinManager& skins,
                size_t totalLibraryMaps);

private:
    enum class CaptureTarget {
        None,
        ManiaLane,
        StdClick1,
        StdClick2
    };

    int rowCountForTab(SettingsTab tab, int maniaKC, size_t skinCount) const;
    void adjustRow(int delta, core::Config& cfg, audio::AudioEngine& audio);
    void activateRow(core::Config& cfg, const core::SkinManager& skins, audio::AudioEngine& audio, SettingsAction& action);

    bool m_open = false;
    float m_slideAnim = 0.0f;
    SettingsTab m_tab = SettingsTab::Gyro;
    int m_selectedRow = 0;
    int m_maniaKeyCount = 4;

    CaptureTarget m_capture = CaptureTarget::None;
    int m_captureLane = 0;
    float m_captureDebounce = 0.0f;
};

} // namespace osu::ui
