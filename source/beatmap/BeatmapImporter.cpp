#include "beatmap/BeatmapImporter.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <minizip/unzip.h>

namespace osu::beatmap {

namespace {

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool endsWithCI(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return toLower(s.substr(s.size() - suffix.size())) == toLower(suffix);
}

std::string sanitizeFolderName(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (char c : raw) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 32 || c == '/' || c == '\\' || c == ':' || c == '*' ||
            c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            out.push_back('_');
        } else {
            out.push_back(c);
        }
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    if (out.empty()) out = "beatmap";
    if (out.size() > 96) out.resize(96);
    return out;
}

std::string uniqueDestDir(const std::string& baseParent, const std::string& desiredName) {
    std::string clean = sanitizeFolderName(desiredName);
    std::string candidate = baseParent + "/" + clean;
    struct stat st{};
    if (stat(candidate.c_str(), &st) != 0) return candidate;

    for (int i = 2; i < 1000; ++i) {
        candidate = baseParent + "/" + clean + "_" + std::to_string(i);
        if (stat(candidate.c_str(), &st) != 0) return candidate;
    }
    return baseParent + "/" + clean + "_new";
}

bool isSafeRelativePath(std::string& entry) {
    for (char& c : entry) {
        if (c == '\\') c = '/';
    }
    while (!entry.empty() && entry[0] == '/') entry.erase(0, 1);
    if (entry.empty()) return false;
    if (entry.find("..") != std::string::npos) {
        // Check segment-level traversal
        size_t start = 0;
        while (start < entry.size()) {
            size_t slash = entry.find('/', start);
            if (slash == std::string::npos) slash = entry.size();
            if (entry.substr(start, slash - start) == "..") return false;
            start = slash + 1;
        }
    }
    return true;
}

bool removeRecursive(const std::string& path) {
    struct stat st{};
    if (stat(path.c_str(), &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        DIR* dir = opendir(path.c_str());
        if (!dir) return false;
        std::vector<std::string> children;
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string name = ent->d_name;
            if (name == "." || name == "..") continue;
            children.push_back(path + "/" + name);
        }
        closedir(dir);
        for (const auto& c : children) removeRecursive(c);
        return rmdir(path.c_str()) == 0;
    }
    return std::remove(path.c_str()) == 0;
}

bool copyFile(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;
    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) {
        fclose(in);
        return false;
    }
    std::vector<unsigned char> buf(32768);
    size_t n;
    bool ok = true;
    while ((n = fread(buf.data(), 1, buf.size(), in)) > 0) {
        if (fwrite(buf.data(), 1, n, out) != n) {
            ok = false;
            break;
        }
    }
    fclose(in);
    fclose(out);
    return ok;
}

bool copyRecursive(const std::string& src, const std::string& dst, int& osuCount) {
    struct stat st{};
    if (stat(src.c_str(), &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        if (!core::Logger::ensureDirRecursive(dst)) return false;
        DIR* dir = opendir(src.c_str());
        if (!dir) return false;
        std::vector<std::string> names;
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string name = ent->d_name;
            if (name == "." || name == "..") continue;
            names.push_back(name);
        }
        closedir(dir);
        for (const auto& name : names) {
            if (!copyRecursive(src + "/" + name, dst + "/" + name, osuCount)) return false;
        }
        return true;
    }
    if (endsWithCI(src, ".osu")) ++osuCount;
    return copyFile(src, dst);
}

int countOsuFiles(const std::string& folder, int depth = 0) {
    if (depth > 2) return 0;
    DIR* dir = opendir(folder.c_str());
    if (!dir) return 0;
    int total = 0;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        std::string full = folder + "/" + name;
        struct stat st{};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) total += countOsuFiles(full, depth + 1);
        else if (endsWithCI(name, ".osu")) ++total;
    }
    closedir(dir);
    return total;
}

} // namespace

bool BeatmapImporter::extractOszFile(const std::string& oszPath, const std::string& destDir, int& extractedOsuCount) {
    extractedOsuCount = 0;
    unzFile zf = unzOpen64(oszPath.c_str());
    if (!zf) {
        core::Logger::error("Importer: failed to open archive %s", oszPath.c_str());
        return false;
    }

    if (!core::Logger::ensureDirRecursive(destDir)) {
        unzClose(zf);
        core::Logger::error("Importer: failed to create destination %s", destDir.c_str());
        return false;
    }

    int err = unzGoToFirstFile(zf);
    std::vector<unsigned char> buf(32768);
    bool ioError = false;

    while (err == UNZ_OK) {
        unz_file_info64 info{};
        char nameBuf[512]{};
        if (unzGetCurrentFileInfo64(zf, &info, nameBuf, sizeof(nameBuf) - 1, nullptr, 0, nullptr, 0) != UNZ_OK) {
            ioError = true;
            break;
        }
        std::string entry = nameBuf;
        if (isSafeRelativePath(entry)) {
            std::string fullPath = destDir + "/" + entry;
            if (entry.back() == '/') {
                core::Logger::ensureDirRecursive(fullPath);
            } else {
                auto slash = fullPath.find_last_of('/');
                if (slash != std::string::npos) {
                    core::Logger::ensureDirRecursive(fullPath.substr(0, slash));
                }
                if (unzOpenCurrentFile(zf) != UNZ_OK) {
                    ioError = true;
                    break;
                }
                FILE* out = fopen(fullPath.c_str(), "wb");
                if (!out) {
                    unzCloseCurrentFile(zf);
                    ioError = true;
                    break;
                }
                int bytesRead = 0;
                while ((bytesRead = unzReadCurrentFile(zf, buf.data(), static_cast<unsigned int>(buf.size()))) > 0) {
                    if (fwrite(buf.data(), 1, static_cast<size_t>(bytesRead), out) != static_cast<size_t>(bytesRead)) {
                        ioError = true;
                        break;
                    }
                }
                fclose(out);
                if (bytesRead < 0) ioError = true;
                unzCloseCurrentFile(zf);
                if (ioError) break;
                if (endsWithCI(entry, ".osu")) {
                    ++extractedOsuCount;
                }
            }
        }
        err = unzGoToNextFile(zf);
    }

    unzClose(zf);
    return !ioError && extractedOsuCount > 0;
}

ImportResult BeatmapImporter::importFromDirectory(const std::string& inboxDir, const std::string& songsDir) {
    ImportResult result;
    core::Logger::ensureDirRecursive(inboxDir);
    core::Logger::ensureDirRecursive(songsDir);

    DIR* dir = opendir(inboxDir.c_str());
    if (!dir) {
        core::Logger::warn("Importer: could not open inbox %s", inboxDir.c_str());
        return result;
    }

    std::vector<std::string> entries;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        entries.push_back(name);
    }
    closedir(dir);

    for (const auto& name : entries) {
        std::string srcPath = inboxDir + "/" + name;
        struct stat st{};
        if (stat(srcPath.c_str(), &st) != 0) continue;

        if (S_ISDIR(st.st_mode)) {
            if (countOsuFiles(srcPath) <= 0) {
                continue;
            }
            std::string dstDir = uniqueDestDir(songsDir, name);
            int copiedOsu = 0;
            bool moved = (rename(srcPath.c_str(), dstDir.c_str()) == 0);
            if (moved) {
                ++result.importedFolders;
                ++result.deletedItems;
                core::Logger::info("Importer: moved folder %s -> %s", srcPath.c_str(), dstDir.c_str());
            } else if (copyRecursive(srcPath, dstDir, copiedOsu) && copiedOsu > 0) {
                ++result.importedFolders;
                if (removeRecursive(srcPath)) ++result.deletedItems;
                core::Logger::info("Importer: copied & deleted folder %s -> %s (%d .osu)", srcPath.c_str(), dstDir.c_str(), copiedOsu);
            } else {
                removeRecursive(dstDir);
                ++result.failedItems;
                result.errors.push_back(name);
                core::Logger::error("Importer: failed to import folder %s", srcPath.c_str());
            }
        } else if (endsWithCI(name, ".osz") || endsWithCI(name, ".zip")) {
            std::string stem = name;
            auto dot = stem.find_last_of('.');
            if (dot != std::string::npos) stem = stem.substr(0, dot);

            std::string dstDir = uniqueDestDir(songsDir, stem);
            int osuCount = 0;
            if (extractOszFile(srcPath, dstDir, osuCount)) {
                ++result.importedOsz;
                if (std::remove(srcPath.c_str()) == 0) {
                    ++result.deletedItems;
                    core::Logger::info("Importer: extracted %s -> %s (%d .osu) and DELETED source.", srcPath.c_str(), dstDir.c_str(), osuCount);
                } else {
                    core::Logger::warn("Importer: extracted %s (%d .osu) but failed to remove source!", srcPath.c_str(), osuCount);
                }
            } else {
                removeRecursive(dstDir);
                ++result.failedItems;
                result.errors.push_back(name);
                core::Logger::error("Importer: failed archive %s (source kept intact).", srcPath.c_str());
            }
        }
    }

    return result;
}

void BeatmapImporter::ensureStarterBeatmaps(const std::string& songsDir) {
    core::Logger::ensureDirRecursive(songsDir);
    if (countOsuFiles(songsDir) > 0) {
        return;
    }

    const std::string starterDir = songsDir + "/circles_starter";
    int count = 0;
    if (extractOszFile("romfs:/tracks/circles.osz", starterDir, count)) {
        // Replace empty official circles.osu with playable Standard + 4K Mania charts
        copyFile("romfs:/tracks/starter-standard.osu", starterDir + "/starter-standard.osu");
        copyFile("romfs:/tracks/starter-mania-4k.osu", starterDir + "/starter-mania-4k.osu");
        core::Logger::info("Installed bundled starter Standard & 4K Mania beatmaps to %s", starterDir.c_str());
    } else {
        core::Logger::warn("Could not extract bundled romfs:/tracks/circles.osz starter.");
    }
}

} // namespace osu::beatmap
