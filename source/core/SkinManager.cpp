#include "core/SkinManager.hpp"
#include "core/Logger.hpp"
#include "core/OsuColour.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <minizip/unzip.h>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace osu::core {

namespace {

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool endsWithCI(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return toLower(s.substr(s.size() - suffix.size())) == toLower(suffix);
}

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string sanitizeName(const std::string& raw) {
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
    if (out.empty()) out = "skin";
    if (out.size() > 80) out.resize(80);
    return out;
}

std::string uniqueDir(const std::string& parent, const std::string& name) {
    std::string clean = sanitizeName(name);
    std::string cand = parent + "/" + clean;
    struct stat st{};
    if (stat(cand.c_str(), &st) != 0) return cand;
    for (int i = 2; i < 500; ++i) {
        cand = parent + "/" + clean + "_" + std::to_string(i);
        if (stat(cand.c_str(), &st) != 0) return cand;
    }
    return parent + "/" + clean + "_new";
}

bool isSafeRelPath(std::string& entry) {
    for (char& c : entry) {
        if (c == '\\') c = '/';
    }
    while (!entry.empty() && entry[0] == '/') entry.erase(0, 1);
    if (entry.empty()) return false;
    size_t start = 0;
    while (start < entry.size()) {
        size_t slash = entry.find('/', start);
        if (slash == std::string::npos) slash = entry.size();
        if (entry.substr(start, slash - start) == "..") return false;
        start = slash + 1;
    }
    return true;
}

bool removeRecursive(const std::string& path) {
    struct stat st{};
    if (stat(path.c_str(), &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        DIR* dir = opendir(path.c_str());
        if (!dir) return false;
        std::vector<std::string> kids;
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string n = ent->d_name;
            if (n == "." || n == "..") continue;
            kids.push_back(path + "/" + n);
        }
        closedir(dir);
        for (const auto& k : kids) removeRecursive(k);
        return rmdir(path.c_str()) == 0;
    }
    return std::remove(path.c_str()) == 0;
}

bool copyFileSimple(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;
    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) { fclose(in); return false; }
    std::vector<unsigned char> buf(32768);
    size_t n;
    bool ok = true;
    while ((n = fread(buf.data(), 1, buf.size(), in)) > 0) {
        if (fwrite(buf.data(), 1, n, out) != n) { ok = false; break; }
    }
    fclose(in);
    fclose(out);
    return ok;
}

bool isSkinFileName(const std::string& name) {
    std::string low = toLower(name);
    return low == "skin.ini" || endsWithCI(low, ".png") || endsWithCI(low, ".wav") || endsWithCI(low, ".ogg") || endsWithCI(low, ".mp3");
}

bool copyRecursiveSkin(const std::string& src, const std::string& dst, int& validCount) {
    struct stat st{};
    if (stat(src.c_str(), &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) {
        if (!Logger::ensureDirRecursive(dst)) return false;
        DIR* dir = opendir(src.c_str());
        if (!dir) return false;
        std::vector<std::string> names;
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string n = ent->d_name;
            if (n == "." || n == "..") continue;
            names.push_back(n);
        }
        closedir(dir);
        for (const auto& n : names) {
            if (!copyRecursiveSkin(src + "/" + n, dst + "/" + n, validCount)) return false;
        }
        return true;
    }
    if (isSkinFileName(src)) ++validCount;
    return copyFileSimple(src, dst);
}

int countSkinFiles(const std::string& folder, int depth = 0) {
    if (depth > 2) return 0;
    DIR* dir = opendir(folder.c_str());
    if (!dir) return 0;
    int total = 0;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string n = ent->d_name;
        if (n == "." || n == "..") continue;
        std::string full = folder + "/" + n;
        struct stat st{};
        if (stat(full.c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) total += countSkinFiles(full, depth + 1);
        else if (isSkinFileName(n)) ++total;
    }
    closedir(dir);
    return total;
}

bool extractOsk(const std::string& oskPath, const std::string& destDir, int& extractedValid) {
    extractedValid = 0;
    unzFile zf = unzOpen64(oskPath.c_str());
    if (!zf) return false;
    if (!Logger::ensureDirRecursive(destDir)) { unzClose(zf); return false; }

    int err = unzGoToFirstFile(zf);
    std::vector<unsigned char> buf(32768);
    bool ioError = false;
    while (err == UNZ_OK) {
        unz_file_info64 info{};
        char nameBuf[512]{};
        if (unzGetCurrentFileInfo64(zf, &info, nameBuf, sizeof(nameBuf) - 1, nullptr, 0, nullptr, 0) != UNZ_OK) {
            ioError = true; break;
        }
        std::string entry = nameBuf;
        if (isSafeRelPath(entry)) {
            std::string fullPath = destDir + "/" + entry;
            if (entry.back() == '/') {
                Logger::ensureDirRecursive(fullPath);
            } else {
                auto slash = fullPath.find_last_of('/');
                if (slash != std::string::npos) Logger::ensureDirRecursive(fullPath.substr(0, slash));
                if (unzOpenCurrentFile(zf) != UNZ_OK) { ioError = true; break; }
                FILE* out = fopen(fullPath.c_str(), "wb");
                if (!out) { unzCloseCurrentFile(zf); ioError = true; break; }
                int n = 0;
                while ((n = unzReadCurrentFile(zf, buf.data(), static_cast<unsigned int>(buf.size()))) > 0) {
                    if (fwrite(buf.data(), 1, static_cast<size_t>(n), out) != static_cast<size_t>(n)) {
                        ioError = true; break;
                    }
                }
                fclose(out);
                if (n < 0) ioError = true;
                unzCloseCurrentFile(zf);
                if (ioError) break;
                if (isSkinFileName(entry)) ++extractedValid;
            }
        }
        err = unzGoToNextFile(zf);
    }
    unzClose(zf);
    return !ioError && extractedValid > 0;
}

std::string findFileCI(const std::string& folder, const std::string& targetName) {
    std::string low = toLower(targetName);
    DIR* dir = opendir(folder.c_str());
    if (!dir) return "";
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string n = ent->d_name;
        if (toLower(n) == low) {
            closedir(dir);
            return folder + "/" + n;
        }
    }
    closedir(dir);
    return "";
}

} // namespace

void SkinManager::shutdown() {
    unloadTextures();
}

void SkinManager::unloadTextures() {
    auto kill = [](SDL_Texture*& t) { if (t) { SDL_DestroyTexture(t); t = nullptr; } };
    kill(m_cursor); kill(m_cursorTrail);
    kill(m_hitCircle); kill(m_hitCircleOverlay); kill(m_approachCircle); kill(m_spinnerCircle);
    kill(m_maniaNote1); kill(m_maniaNote2); kill(m_maniaNoteS);
    kill(m_maniaKey1); kill(m_maniaKey2); kill(m_maniaKeyS);
    m_comboColours = {
        OsuColour::fromHex(0xff66aa),
        OsuColour::fromHex(0x66ccff),
        OsuColour::fromHex(0xffcc22),
        OsuColour::fromHex(0x8866ee)
    };
}

SkinImportResult SkinManager::importFromDirectories(const std::string& skinsInbox,
                                                    const std::string& mapsInbox,
                                                    const std::string& skinsDir) {
    SkinImportResult result;
    m_skinsDir = skinsDir;
    Logger::ensureDirRecursive(skinsInbox);
    Logger::ensureDirRecursive(skinsDir);

    auto scanInbox = [&](const std::string& inbox, bool allowZipAndDirs) {
        DIR* dir = opendir(inbox.c_str());
        if (!dir) return;
        std::vector<std::string> entries;
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string n = ent->d_name;
            if (n == "." || n == "..") continue;
            entries.push_back(n);
        }
        closedir(dir);

        for (const auto& name : entries) {
            std::string src = inbox + "/" + name;
            struct stat st{};
            if (stat(src.c_str(), &st) != 0) continue;

            if (S_ISDIR(st.st_mode)) {
                if (!allowZipAndDirs) continue;
                if (countSkinFiles(src) <= 0) continue;
                std::string dst = uniqueDir(skinsDir, name);
                int valid = 0;
                if (rename(src.c_str(), dst.c_str()) == 0) {
                    ++result.importedFolders;
                    ++result.deletedItems;
                    Logger::info("SkinImporter: moved folder %s -> %s", src.c_str(), dst.c_str());
                } else if (copyRecursiveSkin(src, dst, valid) && valid > 0) {
                    ++result.importedFolders;
                    if (removeRecursive(src)) ++result.deletedItems;
                    Logger::info("SkinImporter: copied & deleted folder %s -> %s", src.c_str(), dst.c_str());
                } else {
                    removeRecursive(dst);
                    ++result.failedItems;
                }
            } else if (endsWithCI(name, ".osk") || (allowZipAndDirs && endsWithCI(name, ".zip"))) {
                std::string stem = name;
                auto dot = stem.find_last_of('.');
                if (dot != std::string::npos) stem = stem.substr(0, dot);
                std::string dst = uniqueDir(skinsDir, stem);
                int valid = 0;
                if (extractOsk(src, dst, valid)) {
                    ++result.importedOsk;
                    if (std::remove(src.c_str()) == 0) ++result.deletedItems;
                    Logger::info("SkinImporter: extracted %s -> %s (%d files) and DELETED source.", src.c_str(), dst.c_str(), valid);
                } else {
                    removeRecursive(dst);
                    ++result.failedItems;
                    Logger::error("SkinImporter: failed %s (kept intact).", src.c_str());
                }
            }
        }
    };

    scanInbox(skinsInbox, true);
    scanInbox(mapsInbox, false); // also pick up .osk files dropped into sdmc:/osumaps
    return result;
}

void SkinManager::scan(const std::string& skinsDir) {
    m_skinsDir = skinsDir;
    Logger::ensureDirRecursive(skinsDir);
    m_skins.clear();
    m_skins.push_back("Default");

    DIR* dir = opendir(skinsDir.c_str());
    if (!dir) return;
    std::vector<std::string> found;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string n = ent->d_name;
        if (n == "." || n == "..") continue;
        std::string full = skinsDir + "/" + n;
        struct stat st{};
        if (stat(full.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            found.push_back(n);
        }
    }
    closedir(dir);
    std::sort(found.begin(), found.end());
    for (auto& s : found) m_skins.push_back(std::move(s));
    Logger::info("SkinManager scanned: %zu skin(s) available.", m_skins.size());
}

void SkinManager::loadSkinIni(const std::string& folder) {
    std::string iniPath = findFileCI(folder, "skin.ini");
    if (iniPath.empty()) return;
    std::ifstream in(iniPath);
    if (!in.is_open()) return;

    std::string section;
    std::string line;
    std::vector<SDL_Color> combos;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line.rfind("//", 0) == 0) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = toLower(line.substr(1, line.size() - 2));
            continue;
        }
        if (section == "colours") {
            auto colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = toLower(trim(line.substr(0, colon)));
            std::string val = trim(line.substr(colon + 1));
            if (key.rfind("combo", 0) == 0 && key.size() == 6 && key[5] >= '1' && key[5] <= '8') {
                std::stringstream ss(val);
                std::string rs, gs, bs;
                if (std::getline(ss, rs, ',') && std::getline(ss, gs, ',') && std::getline(ss, bs, ',')) {
                    try {
                        SDL_Color c{
                            static_cast<uint8_t>(std::clamp(std::stoi(trim(rs)), 0, 255)),
                            static_cast<uint8_t>(std::clamp(std::stoi(trim(gs)), 0, 255)),
                            static_cast<uint8_t>(std::clamp(std::stoi(trim(bs)), 0, 255)),
                            255
                        };
                        combos.push_back(c);
                    } catch (...) {}
                }
            }
        }
    }
    if (!combos.empty()) m_comboColours = std::move(combos);
}

SDL_Texture* SkinManager::loadOptionalTex(SDL_Renderer* r, const std::string& folder, const char* baseName) {
    std::string path = findFileCI(folder, std::string(baseName) + ".png");
    if (path.empty()) path = findFileCI(folder, std::string(baseName) + "@2x.png");
    if (path.empty()) return nullptr;
    SDL_Texture* t = IMG_LoadTexture(r, path.c_str());
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

bool SkinManager::apply(const std::string& skinName, SDL_Renderer* r, audio::AudioEngine& audio) {
    unloadTextures();
    audio.restoreDefaultSamples();

    if (skinName.empty() || skinName == "Default") {
        m_activeSkin = "Default";
        return true;
    }

    std::string folder = m_skinsDir + "/" + skinName;
    struct stat st{};
    if (stat(folder.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        m_activeSkin = "Default";
        return false;
    }

    // Handle nested single-subdirectory archives (common in .osk packs)
    if (findFileCI(folder, "skin.ini").empty()) {
        DIR* d = opendir(folder.c_str());
        if (d) {
            std::string sub;
            int count = 0;
            struct dirent* e;
            while ((e = readdir(d)) != nullptr) {
                std::string n = e->d_name;
                if (n == "." || n == "..") continue;
                std::string fp = folder + "/" + n;
                struct stat sst{};
                if (stat(fp.c_str(), &sst) == 0 && S_ISDIR(sst.st_mode)) {
                    sub = fp;
                    ++count;
                }
            }
            closedir(d);
            if (count == 1 && !sub.empty()) folder = sub;
        }
    }

    loadSkinIni(folder);
    m_cursor           = loadOptionalTex(r, folder, "cursor");
    m_cursorTrail      = loadOptionalTex(r, folder, "cursortrail");
    m_hitCircle        = loadOptionalTex(r, folder, "hitcircle");
    m_hitCircleOverlay = loadOptionalTex(r, folder, "hitcircleoverlay");
    m_approachCircle   = loadOptionalTex(r, folder, "approachcircle");
    m_spinnerCircle    = loadOptionalTex(r, folder, "spinner-circle");
    m_maniaNote1       = loadOptionalTex(r, folder, "mania-note1");
    m_maniaNote2       = loadOptionalTex(r, folder, "mania-note2");
    m_maniaNoteS       = loadOptionalTex(r, folder, "mania-noteS");
    m_maniaKey1        = loadOptionalTex(r, folder, "mania-key1");
    m_maniaKey2        = loadOptionalTex(r, folder, "mania-key2");
    m_maniaKeyS        = loadOptionalTex(r, folder, "mania-keyS");

    audio.applySkinSamples(folder);
    m_activeSkin = skinName;
    Logger::info("Applied skin: %s", skinName.c_str());
    return true;
}

SDL_Texture* SkinManager::maniaNote(int lane, int keyCount) const {
    if ((keyCount == 5 && lane == 2) || (keyCount == 7 && lane == 3)) {
        if (m_maniaNoteS) return m_maniaNoteS;
    }
    if (keyCount == 4) {
        return (lane == 1 || lane == 2) ? (m_maniaNote2 ? m_maniaNote2 : m_maniaNote1) : m_maniaNote1;
    }
    return (lane % 2 == 1) ? (m_maniaNote2 ? m_maniaNote2 : m_maniaNote1) : m_maniaNote1;
}

SDL_Texture* SkinManager::maniaKey(int lane, int keyCount) const {
    if ((keyCount == 5 && lane == 2) || (keyCount == 7 && lane == 3)) {
        if (m_maniaKeyS) return m_maniaKeyS;
    }
    if (keyCount == 4) {
        return (lane == 1 || lane == 2) ? (m_maniaKey2 ? m_maniaKey2 : m_maniaKey1) : m_maniaKey1;
    }
    return (lane % 2 == 1) ? (m_maniaKey2 ? m_maniaKey2 : m_maniaKey1) : m_maniaKey1;
}

SDL_Color SkinManager::comboColour(int idx) const {
    if (m_comboColours.empty()) return OsuColour::pink();
    return m_comboColours[static_cast<size_t>(idx) % m_comboColours.size()];
}

} // namespace osu::core
