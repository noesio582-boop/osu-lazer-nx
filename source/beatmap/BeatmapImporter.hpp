#pragma once

#include <string>
#include <vector>

namespace osu::beatmap {

struct ImportResult {
    int importedOsz = 0;
    int importedFolders = 0;
    int deletedItems = 0;
    int failedItems = 0;
    std::vector<std::string> errors;
};

class BeatmapImporter {
public:
    static ImportResult importFromDirectory(const std::string& inboxDir, const std::string& songsDir);
    static bool extractOszFile(const std::string& oszPath, const std::string& destDir, int& extractedOsuCount);
    static void ensureStarterBeatmaps(const std::string& songsDir);
};

} // namespace osu::beatmap
