#pragma once

#include "core/Config.hpp"

#include <SDL_mixer.h>
#include <cstdint>
#include <string>

namespace osu::audio {

enum class Sfx {
    LogoSelect,
    LogoHeartbeat,
    MenuHover,
    MenuPlay,
    MenuSelect,
    MenuBack,
    SongHover,
    SongConfirm,
    DrawerOpen,
    DrawerClose,
    CheckOn,
    CheckOff,
    UiHover,
    UiSelect,
    Error,
    HitNormal,
    HitClap,
    HitWhistle,
    HitFinish,
    ComboBreak,
    Fail,
    Restart,
    ApplauseS,
    ApplauseA,
    ApplauseB,
    RankPass,
    RankFail,
    Count
};

class AudioEngine {
public:
    bool init(const core::Config& cfg);
    void shutdown();

    void applyVolumes(const core::Config& cfg);
    void applySkinSamples(const std::string& skinFolder);
    void restoreDefaultSamples();
    void playSfx(Sfx sfx);
    void playHitSound(int hitSoundFlags);

    bool playMusic(const std::string& path, double startSec = 0.0, bool loop = false);
    void stopMusic();
    void pauseMusic();
    void resumeMusic();
    bool isMusicPlaying() const;
    const std::string& currentMusicPath() const { return m_currentMusicPath; }

    // High-precision gameplay clock (supports negative lead-in time and pause/resume)
    void startClock(double leadInMs, int offsetMs);
    void pauseClock();
    void resumeClock();
    void notifyMusicStartedAtZero();
    double clockMs() const;
    bool clockPaused() const { return m_clockPaused; }

private:
    static double nowMs();

    bool m_initialized = false;
    Mix_Music* m_music = nullptr;
    std::string m_currentMusicPath;
    Mix_Chunk* m_sfx[static_cast<int>(Sfx::Count)]{};
    Mix_Chunk* m_skinSfx[static_cast<int>(Sfx::Count)]{};

    int m_musicVol = 80;
    int m_sfxVol = 80;

    bool m_clockRunning = false;
    bool m_clockPaused = false;
    double m_clockBasePerfMs = 0.0;
    double m_clockAccumMs = 0.0;
    double m_leadInMs = 0.0;
    double m_offsetMs = 0.0;
};

} // namespace osu::audio
