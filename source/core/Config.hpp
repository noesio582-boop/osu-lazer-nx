#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <switch.h>

namespace osu::core {

struct Config {
    // Gyroscope / Motion
    bool gyroEnabled = true;
    float gyroSensitivity = 1.2f; // 0.2 .. 4.0
    bool gyroInMenus = true;
    bool gyroInvertX = false;
    bool gyroInvertY = false;

    // Sticks & Touch
    float stickSensitivity = 1.2f; // 0.5 .. 3.0
    bool touchGameplayStandard = true;
    bool touchGameplayMania = true;

    // osu!standard controls
    uint64_t stdClick1 = HidNpadButton_ZR;
    uint64_t stdClick2 = HidNpadButton_ZL;
    bool stdFaceButtonsClick = true;
    float cursorScale = 1.0f; // 0.6 .. 1.8

    // osu!mania remappable buttons for keycounts 1..9
    std::array<std::vector<uint64_t>, 10> maniaBindings;
    int maniaScrollSpeed = 22; // 10 .. 40
    bool maniaUpscroll = false;

    // Audio & Visuals
    int masterVolume = 80;
    int musicVolume = 85;
    int effectsVolume = 80;
    int audioOffsetMs = 0;   // -150 .. +150
    int backgroundDim = 65;  // 0 .. 100
    bool showFps = true;

    // Language & Skins
    std::string language = "auto"; // "auto", "es", "en"
    std::string activeSkin = "Default";

    // Default paths
    static constexpr const char* kConfigPath     = "sdmc:/switch/osu-lazer-nx/config.ini";
    static constexpr const char* kScoresPath     = "sdmc:/switch/osu-lazer-nx/scores.ini";
    static constexpr const char* kSongsDir       = "sdmc:/switch/osu-lazer-nx/songs";
    static constexpr const char* kInboxDir       = "sdmc:/osumaps";
    static constexpr const char* kSkinsDir       = "sdmc:/switch/osu-lazer-nx/skins";
    static constexpr const char* kSkinsInboxDir  = "sdmc:/osuskins";

    Config();
    void resetManiaDefaults();
    void applyMania4KPresetShoulders();
    void applyMania4KPresetSplit();
    void load(const std::string& path = kConfigPath);
    bool save(const std::string& path = kConfigPath) const;

    static const char* buttonName(uint64_t btn);
    static std::string buttonNameShort(uint64_t btn);
};

} // namespace osu::core
