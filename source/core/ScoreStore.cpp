#include "core/ScoreStore.hpp"
#include "core/Logger.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace osu::core {

void ScoreStore::load(const std::string& path) {
    m_scores.clear();
    std::ifstream in(path);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        std::stringstream ss(val);
        std::string tok;
        LocalScore s;
        try {
            if (!std::getline(ss, tok, '|')) continue;
            s.score = std::stoll(tok);
            if (!std::getline(ss, tok, '|')) continue;
            s.accuracy = std::stod(tok);
            if (!std::getline(ss, tok, '|')) continue;
            s.maxCombo = std::stoi(tok);
            if (!std::getline(ss, tok, '|')) continue;
            s.rank = static_cast<ScoreRank>(std::stoi(tok));
            s.valid = true;
            m_scores[key] = s;
        } catch (...) {
            continue;
        }
    }
}

bool ScoreStore::save(const std::string& path) const {
    auto pos = path.find_last_of('/');
    if (pos != std::string::npos) {
        Logger::ensureDirRecursive(path.substr(0, pos));
    }
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return false;
    for (const auto& [k, s] : m_scores) {
        if (!s.valid) continue;
        fprintf(f, "%s=%lld|%.4f|%d|%d\n",
                k.c_str(),
                static_cast<long long>(s.score),
                s.accuracy,
                s.maxCombo,
                static_cast<int>(s.rank));
    }
    fclose(f);
    return true;
}

LocalScore ScoreStore::getBest(const std::string& key) const {
    auto it = m_scores.find(key);
    if (it == m_scores.end()) return {};
    return it->second;
}

bool ScoreStore::submit(const std::string& key, const LocalScore& score) {
    if (!score.valid) return false;
    auto it = m_scores.find(key);
    if (it == m_scores.end() || score.score > it->second.score) {
        m_scores[key] = score;
        save();
        return true;
    }
    return false;
}

} // namespace osu::core
