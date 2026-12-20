#pragma once

#include "beatmap/BeatmapData.hpp"

#include <string>

namespace osu::beatmap {

class BeatmapParser {
public:
    static bool parseSummary(const std::string& osuPath, BeatmapSummary& out);
    static bool parseFull(const std::string& osuPath, Beatmap& out);
    static std::string resolveCaseInsensitive(const std::string& folder, const std::string& relativeName);
};

} // namespace osu::beatmap
