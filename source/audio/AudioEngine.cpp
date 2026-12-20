#include "audio/AudioEngine.hpp"
#include "core/Logger.hpp"

#include <SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <dirent.h>

namespace osu::audio {

double AudioEngine::nowMs() {
    static const double invFreq = 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency());
    return static_cast<double>(SDL_GetPerformanceCounter()) * invFreq;
}

bool AudioEngine::init(const core::Config& cfg) {
    int flags = MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_OPUS;
    int inited = Mix_Init(flags);
    core::Logger::info("Mix_Init returned mask 0x%x (requested 0x%x)", inited, flags);

    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 1024) < 0) {
        core::Logger::error("Mix_OpenAudio failed: %s", Mix_GetError());
        return false;
    }
    Mix_AllocateChannels(32);

    auto load = [&](Sfx s, const char* path) {
        Mix_Chunk* c = Mix_LoadWAV(path);
        if (!c) {
            core::Logger::warn("SFX missing/failed: %s (%s)", path, Mix_GetError());
        }
        m_sfx[static_cast<int>(s)] = c;
    };

    load(Sfx::LogoSelect,   "romfs:/samples/menu/osu-logo-select.wav");
    load(Sfx::LogoHeartbeat,"romfs:/samples/menu/osu-logo-heartbeat.wav");
    load(Sfx::MenuHover,    "romfs:/samples/menu/button-hover.wav");
    load(Sfx::MenuPlay,     "romfs:/samples/menu/button-play-select.wav");
    load(Sfx::MenuSelect,   "romfs:/samples/menu/button-default-select.wav");
    load(Sfx::MenuBack,     "romfs:/samples/menu/back-to-logo.wav");
    load(Sfx::SongHover,    "romfs:/samples/songselect/select-difficulty.wav");
    load(Sfx::SongConfirm,  "romfs:/samples/songselect/confirm-selection.wav");
    load(Sfx::DrawerOpen,   "romfs:/samples/songselect/options-pop-in.wav");
    load(Sfx::DrawerClose,  "romfs:/samples/songselect/options-pop-out.wav");
    load(Sfx::CheckOn,      "romfs:/samples/ui/check-on.wav");
    load(Sfx::CheckOff,     "romfs:/samples/ui/check-off.wav");
    load(Sfx::UiHover,      "romfs:/samples/ui/default-hover.wav");
    load(Sfx::UiSelect,     "romfs:/samples/ui/default-select.wav");
    load(Sfx::Error,        "romfs:/samples/ui/generic-error.wav");
    load(Sfx::HitNormal,    "romfs:/samples/gameplay/normal-hitnormal.wav");
    load(Sfx::HitClap,      "romfs:/samples/gameplay/normal-hitclap.wav");
    load(Sfx::HitWhistle,   "romfs:/samples/gameplay/normal-hitwhistle.wav");
    load(Sfx::HitFinish,    "romfs:/samples/gameplay/normal-hitfinish.wav");
    load(Sfx::ComboBreak,   "romfs:/samples/gameplay/combobreak.mp3");
    load(Sfx::Fail,         "romfs:/samples/gameplay/failsound.wav");
    load(Sfx::Restart,      "romfs:/samples/gameplay/restart.wav");
    load(Sfx::ApplauseS,    "romfs:/samples/results/applause-s.wav");
    load(Sfx::ApplauseA,    "romfs:/samples/results/applause-a.wav");
    load(Sfx::ApplauseB,    "romfs:/samples/results/applause-b.wav");
    load(Sfx::RankPass,     "romfs:/samples/results/rank-impact-pass.wav");
    load(Sfx::RankFail,     "romfs:/samples/results/rank-impact-fail.wav");

    m_initialized = true;
    applyVolumes(cfg);
    core::Logger::info("AudioEngine initialized successfully.");
    return true;
}

void AudioEngine::shutdown() {
    if (!m_initialized) return;
    stopMusic();
    restoreDefaultSamples();
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        if (m_sfx[i]) {
            Mix_FreeChunk(m_sfx[i]);
            m_sfx[i] = nullptr;
        }
    }
    Mix_CloseAudio();
    Mix_Quit();
    m_initialized = false;
}

void AudioEngine::restoreDefaultSamples() {
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        if (m_skinSfx[i]) {
            Mix_FreeChunk(m_skinSfx[i]);
            m_skinSfx[i] = nullptr;
        }
    }
}

void AudioEngine::applySkinSamples(const std::string& skinFolder) {
    if (!m_initialized) return;
    restoreDefaultSamples();

    auto findSample = [&](const char* stem) -> std::string {
        DIR* dir = opendir(skinFolder.c_str());
        if (!dir) return "";
        std::string sStem = stem;
        for (char& c : sStem) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string n = ent->d_name;
            std::string low = n;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (low == sStem + ".wav" || low == sStem + ".ogg" || low == sStem + ".mp3") {
                closedir(dir);
                return skinFolder + "/" + n;
            }
        }
        closedir(dir);
        return "";
    };

    auto tryLoad = [&](Sfx s, const char* stem) {
        std::string p = findSample(stem);
        if (p.empty()) return;
        Mix_Chunk* c = Mix_LoadWAV(p.c_str());
        if (c) {
            Mix_VolumeChunk(c, m_sfxVol);
            m_skinSfx[static_cast<int>(s)] = c;
        }
    };

    tryLoad(Sfx::HitNormal,  "normal-hitnormal");
    tryLoad(Sfx::HitClap,    "normal-hitclap");
    tryLoad(Sfx::HitWhistle, "normal-hitwhistle");
    tryLoad(Sfx::HitFinish,  "normal-hitfinish");
    tryLoad(Sfx::ComboBreak, "combobreak");
    tryLoad(Sfx::Fail,       "failsound");
}

void AudioEngine::applyVolumes(const core::Config& cfg) {
    if (!m_initialized) return;
    float master = std::clamp(cfg.masterVolume, 0, 100) / 100.0f;
    m_musicVol = static_cast<int>(std::round(MIX_MAX_VOLUME * master * (std::clamp(cfg.musicVolume, 0, 100) / 100.0f)));
    m_sfxVol   = static_cast<int>(std::round(MIX_MAX_VOLUME * master * (std::clamp(cfg.effectsVolume, 0, 100) / 100.0f)));
    Mix_VolumeMusic(m_musicVol);
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        if (m_sfx[i]) Mix_VolumeChunk(m_sfx[i], m_sfxVol);
        if (m_skinSfx[i]) Mix_VolumeChunk(m_skinSfx[i], m_sfxVol);
    }
}

void AudioEngine::playSfx(Sfx sfx) {
    if (!m_initialized) return;
    int idx = static_cast<int>(sfx);
    if (idx >= 0 && idx < static_cast<int>(Sfx::Count)) {
        Mix_Chunk* c = m_skinSfx[idx] ? m_skinSfx[idx] : m_sfx[idx];
        if (c) Mix_PlayChannel(-1, c, 0);
    }
}

void AudioEngine::playHitSound(int hitSoundFlags) {
    playSfx(Sfx::HitNormal);
    if (hitSoundFlags & 2) playSfx(Sfx::HitWhistle);
    if (hitSoundFlags & 4) playSfx(Sfx::HitFinish);
    if (hitSoundFlags & 8) playSfx(Sfx::HitClap);
}

bool AudioEngine::playMusic(const std::string& path, double startSec, bool loop) {
    if (!m_initialized) return false;
    stopMusic();
    m_music = Mix_LoadMUS(path.c_str());
    if (!m_music) {
        core::Logger::warn("Mix_LoadMUS failed for %s: %s", path.c_str(), Mix_GetError());
        return false;
    }
    m_currentMusicPath = path;
    Mix_VolumeMusic(m_musicVol);
    if (Mix_PlayMusic(m_music, loop ? -1 : 1) != 0) {
        core::Logger::warn("Mix_PlayMusic failed: %s", Mix_GetError());
        Mix_FreeMusic(m_music);
        m_music = nullptr;
        m_currentMusicPath.clear();
        return false;
    }
    if (startSec > 0.05) {
        Mix_SetMusicPosition(startSec);
    }
    return true;
}

void AudioEngine::stopMusic() {
    if (!m_initialized) return;
    Mix_HaltMusic();
    if (m_music) {
        Mix_FreeMusic(m_music);
        m_music = nullptr;
    }
    m_currentMusicPath.clear();
}

void AudioEngine::pauseMusic() {
    if (m_initialized) Mix_PauseMusic();
}

void AudioEngine::resumeMusic() {
    if (m_initialized) Mix_ResumeMusic();
}

bool AudioEngine::isMusicPlaying() const {
    return m_initialized && Mix_PlayingMusic() == 1 && Mix_PausedMusic() == 0;
}

void AudioEngine::startClock(double leadInMs, int offsetMs) {
    m_leadInMs = std::max(0.0, leadInMs);
    m_offsetMs = static_cast<double>(offsetMs);
    m_clockAccumMs = -m_leadInMs;
    m_clockBasePerfMs = nowMs();
    m_clockRunning = true;
    m_clockPaused = false;
}

void AudioEngine::pauseClock() {
    if (!m_clockRunning || m_clockPaused) return;
    m_clockAccumMs += nowMs() - m_clockBasePerfMs;
    m_clockPaused = true;
}

void AudioEngine::resumeClock() {
    if (!m_clockRunning || !m_clockPaused) return;
    m_clockBasePerfMs = nowMs();
    m_clockPaused = false;
}

void AudioEngine::notifyMusicStartedAtZero() {
    m_clockAccumMs = 0.0;
    m_clockBasePerfMs = nowMs();
}

double AudioEngine::clockMs() const {
    if (!m_clockRunning) return 0.0;
    double raw = m_clockPaused ? m_clockAccumMs : (m_clockAccumMs + (nowMs() - m_clockBasePerfMs));
    return raw - m_offsetMs;
}

} // namespace osu::audio
