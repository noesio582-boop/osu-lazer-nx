#include "beatmap/BeatmapLibrary.hpp"
#include "beatmap/BeatmapParser.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <sys/stat.h>

namespace osu::beatmap {

namespace {
bool endsWithOsu(const std::string& s) {
    if (s.size() < 4) return false;
    std::string ext = s.substr(s.size() - 4);
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".osu";
}
} // namespace

void BeatmapLibrary::scan(const std::string& songsDir) {
    m_maps.clear();
    core::Logger::ensureDirRecursive(songsDir);
    scanDir(songsDir, 0);

    std::sort(m_maps.begin(), m_maps.end(), [](const BeatmapSummary& a, const BeatmapSummary& b) {
        if (a.title != b.title) return a.title < b.title;
        if (a.artist != b.artist) return a.artist < b.artist;
        if (a.mode != b.mode) return static_cast<int>(a.mode) < static_cast<int>(b.mode);
        return a.starRating < b.starRating;
    });

    core::Logger::info("BeatmapLibrary scanned: %zu playable difficulties found.", m_maps.size());
}

void BeatmapLibrary::scanDir(const std::string& dirPath, int depth) {
    if (depth > 2) return;
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return;

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        std::string full = dirPath + "/" + name;
        struct stat st{};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            scanDir(full, depth + 1);
        } else if (endsWithOsu(name)) {
            BeatmapSummary s;
            if (BeatmapParser::parseSummary(full, s)) {
                if (s.mode == GameMode::Standard || s.mode == GameMode::Mania) {
                    m_maps.push_back(std::move(s));
                }
            }
        }
    }
    closedir(dir);
}

std::vector<int> BeatmapLibrary::filteredIndices(ModeFilter filter) const {
    std::vector<int> out;
    out.reserve(m_maps.size());
    for (size_t i = 0; i < m_maps.size(); ++i) {
        if (filter == ModeFilter::All ||
            (filter == ModeFilter::Standard && m_maps[i].mode == GameMode::Standard) ||
            (filter == ModeFilter::Mania && m_maps[i].mode == GameMode::Mania)) {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

} // namespace osu::beatmap
