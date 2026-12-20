#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace osu::beatmap {

enum class GameMode : int {
    Standard = 0,
    Taiko = 1,
    Catch = 2,
    Mania = 3
};

enum class HitObjectType : int {
    Circle = 0,
    Slider = 1,
    Spinner = 2,
    ManiaNote = 3,
    ManiaHold = 4
};

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct TimingPoint {
    double timeMs = 0.0;
    double beatLength = 500.0; // uninherited: ms per beat; inherited: -100 / SV
    int meter = 4;
    bool uninherited = true;
    int volume = 100;
    bool kiai = false;
};

struct HitObject {
    HitObjectType type = HitObjectType::Circle;
    float x = 256.0f;
    float y = 192.0f;
    int timeMs = 0;
    int endTimeMs = 0;
    int hitSound = 0;
    bool newCombo = false;
    int comboIndex = 0;
    int comboNumber = 1;

    // Slider specific
    int repeats = 1;
    double pixelLength = 0.0;
    double sliderDurationMs = 0.0;
    std::vector<Vec2> curvePoints;

    // Mania specific
    int lane = 0;
};

struct BeatmapSummary {
    std::string osuPath;
    std::string folderPath;
    std::string setKey;   // folder basename
    std::string scoreKey; // folder/filename

    std::string title;
    std::string artist;
    std::string creator;
    std::string version;
    std::string audioFilename;
    std::string audioPath;
    std::string backgroundFilename;
    std::string backgroundPath;

    int audioLeadInMs = 0;
    int previewTimeMs = 0;
    GameMode mode = GameMode::Standard;

    float hp = 5.0f;
    float cs = 4.0f;
    float od = 5.0f;
    float ar = 5.0f;
    float sliderMultiplier = 1.4f;
    int keyCount = 4;

    double bpm = 120.0;
    int lengthMs = 0;
    int objectCount = 0;
    double starRating = 1.5;
};

struct Beatmap {
    BeatmapSummary info;
    std::vector<TimingPoint> timingPoints;
    std::vector<HitObject> hitObjects;
};

} // namespace osu::beatmap
