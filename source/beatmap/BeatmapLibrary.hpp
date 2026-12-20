#pragma once

#include "beatmap/BeatmapData.hpp"

#include <string>
#include <vector>

namespace osu::beatmap {

enum class ModeFilter {
    All,
    Standard,
    Mania
};

class BeatmapLibrary {
public:
    void scan(const std::string& songsDir);
    const std::vector<BeatmapSummary>& all() const { return m_maps; }
    std::vector<int> filteredIndices(ModeFilter filter) const;
    size_t count() const { return m_maps.size(); }

private:
    void scanDir(const std::string& dir, int depth);
    std::vector<BeatmapSummary> m_maps;
};

} // namespace osu::beatmap
