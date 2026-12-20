#pragma once

#include "core/OsuColour.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace osu::core {

struct LocalScore {
    int64_t score = 0;
    double accuracy = 0.0;
    int maxCombo = 0;
    ScoreRank rank = ScoreRank::D;
    bool valid = false;
};

class ScoreStore {
public:
    void load(const std::string& path = "sdmc:/switch/osu-lazer-nx/scores.ini");
    bool save(const std::string& path = "sdmc:/switch/osu-lazer-nx/scores.ini") const;
    LocalScore getBest(const std::string& key) const;
    bool submit(const std::string& key, const LocalScore& score);

private:
    std::unordered_map<std::string, LocalScore> m_scores;
};

} // namespace osu::core
