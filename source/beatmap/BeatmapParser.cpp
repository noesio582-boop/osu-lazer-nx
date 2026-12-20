#include "beatmap/BeatmapParser.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <dirent.h>
#include <fstream>
#include <sstream>

namespace osu::beatmap {

namespace {

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

std::string toLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find(delim, start);
        if (pos == std::string::npos) {
            out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

double safeStod(const std::string& s, double def = 0.0) {
    try { return std::stod(trim(s)); } catch (...) { return def; }
}

int safeStoi(const std::string& s, int def = 0) {
    try { return std::stoi(trim(s)); } catch (...) { return def; }
}

float safeStof(const std::string& s, float def = 0.0f) {
    try { return std::stof(trim(s)); } catch (...) { return def; }
}

std::string dirName(const std::string& path) {
    auto p = path.find_last_of('/');
    return (p == std::string::npos) ? "" : path.substr(0, p);
}

std::string baseName(const std::string& path) {
    auto p = path.find_last_of('/');
    return (p == std::string::npos) ? path : path.substr(p + 1);
}

float dist(Vec2 a, Vec2 b) {
    return std::hypot(b.x - a.x, b.y - a.y);
}

std::vector<Vec2> evalBezierSegment(const std::vector<Vec2>& ctrl) {
    std::vector<Vec2> out;
    if (ctrl.size() < 2) return ctrl;
    int steps = std::max(8, static_cast<int>(ctrl.size()) * 10);
    std::vector<Vec2> work(ctrl.size());
    out.reserve(steps + 1);
    for (int s = 0; s <= steps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(steps);
        for (size_t i = 0; i < ctrl.size(); ++i) work[i] = ctrl[i];
        for (size_t k = ctrl.size() - 1; k > 0; --k) {
            for (size_t i = 0; i < k; ++i) {
                work[i].x = work[i].x + (work[i + 1].x - work[i].x) * t;
                work[i].y = work[i].y + (work[i + 1].y - work[i].y) * t;
            }
        }
        out.push_back(work[0]);
    }
    return out;
}

std::vector<Vec2> buildBezier(const std::vector<Vec2>& pts) {
    std::vector<Vec2> out;
    std::vector<Vec2> seg;
    for (size_t i = 0; i < pts.size(); ++i) {
        if (!seg.empty() && dist(seg.back(), pts[i]) < 0.001f) {
            auto sub = evalBezierSegment(seg);
            for (const auto& p : sub) {
                if (out.empty() || dist(out.back(), p) > 0.5f) out.push_back(p);
            }
            seg.clear();
        }
        seg.push_back(pts[i]);
    }
    if (!seg.empty()) {
        auto sub = evalBezierSegment(seg);
        for (const auto& p : sub) {
            if (out.empty() || dist(out.back(), p) > 0.5f) out.push_back(p);
        }
    }
    return out;
}

std::vector<Vec2> buildPerfectCircle(Vec2 a, Vec2 b, Vec2 c) {
    double d = 2.0 * (a.x * (b.y - c.y) + b.x * (c.y - a.y) + c.x * (a.y - b.y));
    if (std::fabs(d) < 1e-4) {
        return buildBezier({a, b, c});
    }
    double a2 = a.x * a.x + a.y * a.y;
    double b2 = b.x * b.x + b.y * b.y;
    double c2 = c.x * c.x + c.y * c.y;
    double ux = (a2 * (b.y - c.y) + b2 * (c.y - a.y) + c2 * (a.y - b.y)) / d;
    double uy = (a2 * (c.x - b.x) + b2 * (a.x - c.x) + c2 * (b.x - a.x)) / d;
    double r = std::hypot(a.x - ux, a.y - uy);
    if (r < 1.0 || r > 5000.0) {
        return buildBezier({a, b, c});
    }

    double tStart = std::atan2(a.y - uy, a.x - ux);
    double tMid = std::atan2(b.y - uy, b.x - ux);
    double tEnd = std::atan2(c.y - uy, c.x - ux);

    constexpr double kTwoPi = 6.283185307179586;
    auto normPos = [&](double ang) {
        while (ang < 0.0) ang += kTwoPi;
        while (ang >= kTwoPi) ang -= kTwoPi;
        return ang;
    };
    double relMid = normPos(tMid - tStart);
    double relEnd = normPos(tEnd - tStart);
    double span = (relMid <= relEnd) ? relEnd : (relEnd - kTwoPi);

    int steps = std::clamp(static_cast<int>(std::fabs(span) * r / 6.0), 12, 96);
    std::vector<Vec2> out;
    out.reserve(steps + 1);
    for (int i = 0; i <= steps; ++i) {
        double ang = tStart + span * (static_cast<double>(i) / steps);
        out.push_back({static_cast<float>(ux + r * std::cos(ang)),
                       static_cast<float>(uy + r * std::sin(ang))});
    }
    return out;
}

std::vector<Vec2> buildCatmull(const std::vector<Vec2>& pts) {
    if (pts.size() < 2) return pts;
    std::vector<Vec2> out;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        Vec2 p0 = (i == 0) ? pts[i] : pts[i - 1];
        Vec2 p1 = pts[i];
        Vec2 p2 = pts[i + 1];
        Vec2 p3 = (i + 2 < pts.size()) ? pts[i + 2] : pts[i + 1];
        for (int s = 0; s < 16; ++s) {
            float t = static_cast<float>(s) / 16.0f;
            float t2 = t * t;
            float t3 = t2 * t;
            Vec2 v;
            v.x = 0.5f * ((2.0f * p1.x) + (-p0.x + p2.x) * t +
                          (2.0f * p0.x - 5.0f * p1.x + 4.0f * p2.x - p3.x) * t2 +
                          (-p0.x + 3.0f * p1.x - 3.0f * p2.x + p3.x) * t3);
            v.y = 0.5f * ((2.0f * p1.y) + (-p0.y + p2.y) * t +
                          (2.0f * p0.y - 5.0f * p1.y + 4.0f * p2.y - p3.y) * t2 +
                          (-p0.y + 3.0f * p1.y - 3.0f * p2.y + p3.y) * t3);
            out.push_back(v);
        }
    }
    out.push_back(pts.back());
    return out;
}

std::vector<Vec2> trimToLength(const std::vector<Vec2>& raw, double targetLen) {
    if (raw.size() < 2 || targetLen <= 1.0) return raw;
    std::vector<Vec2> out;
    out.push_back(raw[0]);
    double acc = 0.0;
    for (size_t i = 1; i < raw.size(); ++i) {
        double seg = dist(raw[i - 1], raw[i]);
        if (seg < 0.0001) continue;
        if (acc + seg >= targetLen) {
            double rem = targetLen - acc;
            float frac = static_cast<float>(rem / seg);
            out.push_back({
                raw[i - 1].x + (raw[i].x - raw[i - 1].x) * frac,
                raw[i - 1].y + (raw[i].y - raw[i - 1].y) * frac
            });
            return out;
        }
        out.push_back(raw[i]);
        acc += seg;
    }
    return out;
}

void estimateTimingAndStars(BeatmapSummary& info,
                            const std::vector<TimingPoint>& tps,
                            int firstTime, int lastTime,
                            double totalJumpDist, int holdCount) {
    double firstBeatLen = 500.0;
    for (const auto& tp : tps) {
        if (tp.uninherited && tp.beatLength > 0.0) {
            firstBeatLen = tp.beatLength;
            break;
        }
    }
    info.bpm = std::clamp(60000.0 / firstBeatLen, 10.0, 999.0);
    info.lengthMs = (lastTime > firstTime) ? lastTime : 0;

    double spanSec = std::max(5.0, (lastTime - firstTime) / 1000.0);
    double nps = info.objectCount / spanSec;
    if (info.mode == GameMode::Mania) {
        double lnFactor = (info.objectCount > 0) ? (static_cast<double>(holdCount) / info.objectCount) : 0.0;
        double stars = 0.55 + std::pow(nps, 0.78) * 0.72 + lnFactor * 0.45 + info.od * 0.06 + info.keyCount * 0.04;
        info.starRating = std::clamp(stars, 0.4, 10.5);
    } else {
        double avgJump = (info.objectCount > 1) ? (totalJumpDist / (info.objectCount - 1)) : 0.0;
        double stars = 0.45 + std::pow(nps, 0.72) * 0.75 + (avgJump / 180.0) * 1.1 + info.ar * 0.08 + info.cs * 0.06;
        info.starRating = std::clamp(stars, 0.4, 10.5);
    }
}

void getActiveTiming(const std::vector<TimingPoint>& tps, int timeMs,
                     double& beatLengthOut, double& svMultOut) {
    beatLengthOut = 500.0;
    svMultOut = 1.0;
    bool foundUninherited = false;
    for (const auto& tp : tps) {
        if (tp.timeMs > timeMs + 0.5) {
            if (foundUninherited) break;
        }
        if (tp.uninherited && tp.beatLength > 0.0) {
            beatLengthOut = tp.beatLength;
            svMultOut = 1.0;
            foundUninherited = true;
        } else if (!tp.uninherited && tp.beatLength < 0.0) {
            svMultOut = std::clamp(-100.0 / tp.beatLength, 0.1, 10.0);
        }
    }
}

bool parseInternal(const std::string& osuPath, Beatmap& out, bool fullObjects) {
    std::ifstream in(osuPath, std::ios::binary);
    if (!in.is_open()) return false;

    out = Beatmap{};
    out.info.osuPath = osuPath;
    out.info.folderPath = dirName(osuPath);
    out.info.setKey = baseName(out.info.folderPath);
    out.info.scoreKey = out.info.setKey + "/" + baseName(osuPath);

    std::string section;
    std::string line;
    bool firstLine = true;

    int firstTime = -1;
    int lastTime = 0;
    int objCount = 0;
    int holdCount = 0;
    double totalJump = 0.0;
    Vec2 prevPos{256.0f, 192.0f};
    bool hasPrevPos = false;
    int comboIndex = 0;
    int comboNumber = 1;

    while (std::getline(in, line)) {
        if (firstLine) {
            firstLine = false;
            if (line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
        }
        line = trim(line);
        if (line.empty() || line.rfind("//", 0) == 0) continue;

        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }

        if (section == "General" || section == "Metadata" || section == "Difficulty") {
            auto colon = line.find(':');
            if (colon == std::string::npos) continue;
            std::string key = trim(line.substr(0, colon));
            std::string val = trim(line.substr(colon + 1));

            if (section == "General") {
                if (key == "AudioFilename") out.info.audioFilename = val;
                else if (key == "AudioLeadIn") out.info.audioLeadInMs = safeStoi(val, 0);
                else if (key == "PreviewTime") out.info.previewTimeMs = safeStoi(val, 0);
                else if (key == "Mode") out.info.mode = static_cast<GameMode>(safeStoi(val, 0));
            } else if (section == "Metadata") {
                if (key == "Title") out.info.title = val;
                else if (key == "TitleUnicode" && out.info.title.empty()) out.info.title = val;
                else if (key == "Artist") out.info.artist = val;
                else if (key == "ArtistUnicode" && out.info.artist.empty()) out.info.artist = val;
                else if (key == "Creator") out.info.creator = val;
                else if (key == "Version") out.info.version = val;
            } else if (section == "Difficulty") {
                if (key == "HPDrainRate") out.info.hp = safeStof(val, 5.0f);
                else if (key == "CircleSize") out.info.cs = safeStof(val, 4.0f);
                else if (key == "OverallDifficulty") out.info.od = safeStof(val, 5.0f);
                else if (key == "ApproachRate") out.info.ar = safeStof(val, 5.0f);
                else if (key == "SliderMultiplier") out.info.sliderMultiplier = safeStof(val, 1.4f);
            }
        } else if (section == "Events") {
            if (out.info.backgroundFilename.empty() &&
                (line.rfind("0,0,", 0) == 0 || line.rfind("0, 0,", 0) == 0)) {
                auto parts = split(line, ',');
                if (parts.size() >= 3) {
                    std::string bg = trim(parts[2]);
                    if (bg.size() >= 2 && bg.front() == '"' && bg.back() == '"') {
                        bg = bg.substr(1, bg.size() - 2);
                    }
                    out.info.backgroundFilename = bg;
                }
            }
        } else if (section == "TimingPoints") {
            auto parts = split(line, ',');
            if (parts.size() >= 2) {
                TimingPoint tp;
                tp.timeMs = safeStod(parts[0], 0.0);
                tp.beatLength = safeStod(parts[1], 500.0);
                if (parts.size() >= 3) tp.meter = safeStoi(parts[2], 4);
                if (parts.size() >= 6) tp.volume = safeStoi(parts[5], 100);
                if (parts.size() >= 7) tp.uninherited = (safeStoi(parts[6], 1) == 1);
                if (parts.size() >= 8) tp.kiai = (safeStoi(parts[7], 0) & 1) != 0;
                out.timingPoints.push_back(tp);
            }
        } else if (section == "HitObjects") {
            auto parts = split(line, ',');
            if (parts.size() < 4) continue;

            float x = safeStof(parts[0], 256.0f);
            float y = safeStof(parts[1], 192.0f);
            int timeMs = safeStoi(parts[2], 0);
            int typeFlags = safeStoi(parts[3], 1);
            int hitSound = (parts.size() >= 5) ? safeStoi(parts[4], 0) : 0;

            if (firstTime < 0) firstTime = timeMs;
            int objEnd = timeMs;

            int kc = std::clamp(static_cast<int>(std::lround(out.info.cs)), 1, 9);
            out.info.keyCount = kc;

            bool isHold = (typeFlags & 128) != 0;
            bool isSpinner = (typeFlags & 8) != 0;
            bool isSlider = (typeFlags & 2) != 0;

            if (out.info.mode == GameMode::Mania) {
                if (isHold) ++holdCount;
                if (isHold && parts.size() >= 6) {
                    auto extra = split(parts[5], ':');
                    objEnd = std::max(timeMs, safeStoi(extra[0], timeMs));
                }
                if (fullObjects) {
                    HitObject obj;
                    obj.x = x;
                    obj.y = y;
                    obj.timeMs = timeMs;
                    obj.endTimeMs = objEnd;
                    obj.hitSound = hitSound;
                    obj.type = isHold ? HitObjectType::ManiaHold : HitObjectType::ManiaNote;
                    obj.lane = std::clamp(static_cast<int>(std::floor(x * kc / 512.0f)), 0, kc - 1);
                    out.hitObjects.push_back(std::move(obj));
                }
            } else {
                if (hasPrevPos) {
                    totalJump += dist(prevPos, {x, y});
                }
                prevPos = {x, y};
                hasPrevPos = true;

                if (isSpinner && parts.size() >= 6) {
                    objEnd = std::max(timeMs, safeStoi(parts[5], timeMs));
                }
                if (fullObjects) {
                    HitObject obj;
                    obj.x = x;
                    obj.y = y;
                    obj.timeMs = timeMs;
                    obj.endTimeMs = objEnd;
                    obj.hitSound = hitSound;
                    obj.newCombo = (typeFlags & 4) != 0;
                    if (obj.newCombo) {
                        int skip = (typeFlags >> 4) & 7;
                        comboIndex += 1 + skip;
                        comboNumber = 1;
                    }
                    obj.comboIndex = comboIndex;
                    obj.comboNumber = comboNumber++;

                    if (isSlider && parts.size() >= 8) {
                        obj.type = HitObjectType::Slider;
                        std::string curveStr = parts[5];
                        obj.repeats = std::max(1, safeStoi(parts[6], 1));
                        obj.pixelLength = std::max(1.0, safeStod(parts[7], 100.0));

                        auto cparts = split(curveStr, '|');
                        char curveType = cparts.empty() || cparts[0].empty() ? 'B' : cparts[0][0];
                        std::vector<Vec2> anchors;
                        anchors.push_back({x, y});
                        for (size_t i = 1; i < cparts.size(); ++i) {
                            auto xy = split(cparts[i], ':');
                            if (xy.size() >= 2) {
                                anchors.push_back({safeStof(xy[0], x), safeStof(xy[1], y)});
                            }
                        }

                        std::vector<Vec2> rawCurve;
                        if (curveType == 'L') {
                            rawCurve = anchors;
                        } else if (curveType == 'P' && anchors.size() == 3) {
                            rawCurve = buildPerfectCircle(anchors[0], anchors[1], anchors[2]);
                        } else if (curveType == 'C') {
                            rawCurve = buildCatmull(anchors);
                        } else {
                            rawCurve = buildBezier(anchors);
                        }
                        if (rawCurve.size() < 2) {
                            rawCurve = {{x, y}, {x + 1.0f, y}};
                        }
                        obj.curvePoints = trimToLength(rawCurve, obj.pixelLength);

                        double beatLen = 500.0;
                        double svMult = 1.0;
                        getActiveTiming(out.timingPoints, timeMs, beatLen, svMult);
                        double pxPerBeat = std::max(10.0, static_cast<double>(out.info.sliderMultiplier) * 100.0 * svMult);
                        obj.sliderDurationMs = std::max(40.0, (obj.pixelLength / pxPerBeat) * beatLen);
                        obj.endTimeMs = timeMs + static_cast<int>(std::round(obj.sliderDurationMs * obj.repeats));
                        objEnd = obj.endTimeMs;
                    } else if (isSpinner) {
                        obj.type = HitObjectType::Spinner;
                        obj.x = 256.0f;
                        obj.y = 192.0f;
                    } else {
                        obj.type = HitObjectType::Circle;
                    }
                    out.hitObjects.push_back(std::move(obj));
                }
            }

            if (objEnd > lastTime) lastTime = objEnd;
            ++objCount;
        }
    }

    if (out.info.title.empty()) out.info.title = baseName(out.info.folderPath);
    if (out.info.artist.empty()) out.info.artist = "Desconocido";
    if (out.info.version.empty()) out.info.version = "Normal";
    if (out.info.mode == GameMode::Mania) {
        out.info.keyCount = std::clamp(static_cast<int>(std::lround(out.info.cs)), 1, 9);
    }

    out.info.objectCount = objCount;
    if (firstTime < 0) firstTime = 0;

    if (!out.info.audioFilename.empty()) {
        out.info.audioPath = BeatmapParser::resolveCaseInsensitive(out.info.folderPath, out.info.audioFilename);
    }
    if (!out.info.backgroundFilename.empty()) {
        out.info.backgroundPath = BeatmapParser::resolveCaseInsensitive(out.info.folderPath, out.info.backgroundFilename);
    }

    std::sort(out.timingPoints.begin(), out.timingPoints.end(),
              [](const TimingPoint& a, const TimingPoint& b) {
                  if (std::fabs(a.timeMs - b.timeMs) > 0.01) return a.timeMs < b.timeMs;
                  return a.uninherited && !b.uninherited;
              });

    if (fullObjects) {
        std::sort(out.hitObjects.begin(), out.hitObjects.end(),
                  [](const HitObject& a, const HitObject& b) {
                      return a.timeMs < b.timeMs;
                  });
    }

    estimateTimingAndStars(out.info, out.timingPoints, firstTime, lastTime, totalJump, holdCount);
    return objCount > 0;
}

} // namespace

std::string BeatmapParser::resolveCaseInsensitive(const std::string& folder, const std::string& relativeName) {
    std::string norm = relativeName;
    for (char& c : norm) {
        if (c == '\\') c = '/';
    }
    std::string direct = folder + "/" + norm;
    std::ifstream test(direct);
    if (test.good()) return direct;

    // Fallback scan for case-insensitive basename inside folder
    std::string targetLower = toLower(baseName(norm));
    DIR* dir = opendir(folder.c_str());
    if (!dir) return direct;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (toLower(name) == targetLower) {
            closedir(dir);
            return folder + "/" + name;
        }
    }
    closedir(dir);
    return direct;
}

bool BeatmapParser::parseSummary(const std::string& osuPath, BeatmapSummary& out) {
    Beatmap tmp;
    if (!parseInternal(osuPath, tmp, false)) return false;
    out = std::move(tmp.info);
    return true;
}

bool BeatmapParser::parseFull(const std::string& osuPath, Beatmap& out) {
    return parseInternal(osuPath, out, true);
}

} // namespace osu::beatmap
