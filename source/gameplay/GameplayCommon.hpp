#pragma once

#include "beatmap/BeatmapData.hpp"
#include "core/OsuColour.hpp"

#include <SDL.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace osu::gameplay {

struct PlayResult {
    beatmap::GameMode mode = beatmap::GameMode::Standard;
    int64_t score = 0;
    double accuracy = 100.0;
    int combo = 0;
    int maxCombo = 0;
    int countMax = 0;
    int count300 = 0;
    int count200 = 0;
    int count100 = 0;
    int count50 = 0;
    int countMiss = 0;
    float hp = 1.0f;
    bool passed = true;
    bool failed = false;
    bool finished = false;
    core::ScoreRank rank = core::ScoreRank::S;
    std::vector<float> hitErrors;
};

struct JudgementPopup {
    std::string text;
    float x = 640.0f;
    float y = 360.0f;
    SDL_Color color{255, 255, 255, 255};
    float timer = 0.0f;
    float duration = 0.55f;
};

inline core::ScoreRank computeRank(const PlayResult& r) {
    if (r.failed) return core::ScoreRank::F;
    int total = r.countMax + r.count300 + r.count200 + r.count100 + r.count50 + r.countMiss;
    if (total <= 0) return core::ScoreRank::D;

    if (r.mode == beatmap::GameMode::Mania) {
        if (r.accuracy >= 99.99 && r.countMiss == 0) return core::ScoreRank::X;
        if (r.accuracy > 95.0) return core::ScoreRank::S;
        if (r.accuracy > 90.0) return core::ScoreRank::A;
        if (r.accuracy > 80.0) return core::ScoreRank::B;
        if (r.accuracy > 70.0) return core::ScoreRank::C;
        return core::ScoreRank::D;
    }

    double p300 = static_cast<double>(r.count300 + r.countMax) / total;
    double p50 = static_cast<double>(r.count50) / total;
    if (p300 >= 0.9999 && r.countMiss == 0) return core::ScoreRank::X;
    if (p300 > 0.90 && p50 <= 0.01 && r.countMiss == 0) return core::ScoreRank::S;
    if ((p300 > 0.80 && r.countMiss == 0) || p300 > 0.90) return core::ScoreRank::A;
    if ((p300 > 0.70 && r.countMiss == 0) || p300 > 0.80) return core::ScoreRank::B;
    if (p300 > 0.60) return core::ScoreRank::C;
    return core::ScoreRank::D;
}

inline void recalcAccuracy(PlayResult& r) {
    if (r.mode == beatmap::GameMode::Mania) {
        int total = r.countMax + r.count300 + r.count200 + r.count100 + r.count50 + r.countMiss;
        if (total <= 0) { r.accuracy = 100.0; return; }
        double num = (r.countMax + r.count300) * 300.0 + r.count200 * 200.0 + r.count100 * 100.0 + r.count50 * 50.0;
        r.accuracy = std::clamp(num / (total * 300.0) * 100.0, 0.0, 100.0);
    } else {
        int total = r.count300 + r.count100 + r.count50 + r.countMiss;
        if (total <= 0) { r.accuracy = 100.0; return; }
        double num = r.count300 * 300.0 + r.count100 * 100.0 + r.count50 * 50.0;
        r.accuracy = std::clamp(num / (total * 300.0) * 100.0, 0.0, 100.0);
    }
}

} // namespace osu::gameplay
