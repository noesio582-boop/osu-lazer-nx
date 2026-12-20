#include "core/Config.hpp"
#include "core/Localization.hpp"
#include "core/Logger.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace osu::core {

Config::Config() {
    resetManiaDefaults();
}

void Config::resetManiaDefaults() {
    maniaBindings[0] = {};
    maniaBindings[1] = {HidNpadButton_A};
    maniaBindings[2] = {HidNpadButton_Left, HidNpadButton_A};
    maniaBindings[3] = {HidNpadButton_Left, HidNpadButton_L, HidNpadButton_A};
    maniaBindings[4] = {HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Y, HidNpadButton_A};
    maniaBindings[5] = {HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_L, HidNpadButton_Y, HidNpadButton_A};
    maniaBindings[6] = {HidNpadButton_ZL, HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Y, HidNpadButton_A, HidNpadButton_ZR};
    maniaBindings[7] = {HidNpadButton_ZL, HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_L, HidNpadButton_Y, HidNpadButton_A, HidNpadButton_ZR};
    maniaBindings[8] = {HidNpadButton_ZL, HidNpadButton_L, HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Y, HidNpadButton_A, HidNpadButton_R, HidNpadButton_ZR};
    maniaBindings[9] = {HidNpadButton_ZL, HidNpadButton_L, HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_StickL, HidNpadButton_Y, HidNpadButton_A, HidNpadButton_R, HidNpadButton_ZR};
}

void Config::applyMania4KPresetShoulders() {
    maniaBindings[4] = {HidNpadButton_ZL, HidNpadButton_L, HidNpadButton_R, HidNpadButton_ZR};
}

void Config::applyMania4KPresetSplit() {
    maniaBindings[4] = {HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Y, HidNpadButton_A};
}

const char* Config::buttonName(uint64_t btn) {
    if (btn == HidNpadButton_A)       return "A";
    if (btn == HidNpadButton_B)       return "B";
    if (btn == HidNpadButton_X)       return "X";
    if (btn == HidNpadButton_Y)       return "Y";
    if (btn == HidNpadButton_L)       return "L";
    if (btn == HidNpadButton_R)       return "R";
    if (btn == HidNpadButton_ZL)      return "ZL";
    if (btn == HidNpadButton_ZR)      return "ZR";
    if (btn == HidNpadButton_Left)    return L("Izq", "Left");
    if (btn == HidNpadButton_Up)      return L("Arr", "Up");
    if (btn == HidNpadButton_Right)   return L("Der", "Right");
    if (btn == HidNpadButton_Down)    return L("Aba", "Down");
    if (btn == HidNpadButton_StickL)  return "L3";
    if (btn == HidNpadButton_StickR)  return "R3";
    if (btn == HidNpadButton_LeftSL)  return "SL-L";
    if (btn == HidNpadButton_LeftSR)  return "SR-L";
    if (btn == HidNpadButton_RightSL) return "SL-R";
    if (btn == HidNpadButton_RightSR) return "SR-R";
    if (btn == HidNpadButton_Minus)   return "-";
    if (btn == HidNpadButton_Plus)    return "+";
    return "?";
}

std::string Config::buttonNameShort(uint64_t btn) {
    if (btn == HidNpadButton_Left)    return "←";
    if (btn == HidNpadButton_Up)      return "↑";
    if (btn == HidNpadButton_Right)   return "→";
    if (btn == HidNpadButton_Down)    return "↓";
    return buttonName(btn);
}

static std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

static bool parseBool(const std::string& v, bool fallback) {
    if (v == "1" || v == "true" || v == "True") return true;
    if (v == "0" || v == "false" || v == "False") return false;
    return fallback;
}

static uint64_t parseU64(const std::string& v, uint64_t fallback) {
    try { return std::stoull(v); } catch (...) { return fallback; }
}

static int parseInt(const std::string& v, int fallback) {
    try { return std::stoi(v); } catch (...) { return fallback; }
}

static float parseFloat(const std::string& v, float fallback) {
    try { return std::stof(v); } catch (...) { return fallback; }
}

void Config::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        Logger::info("Config not found at %s; creating defaults.", path.c_str());
        save(path);
        return;
    }

    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));

        if (key == "gyro_enabled") gyroEnabled = parseBool(val, gyroEnabled);
        else if (key == "gyro_sensitivity") gyroSensitivity = std::clamp(parseFloat(val, gyroSensitivity), 0.2f, 4.0f);
        else if (key == "gyro_in_menus") gyroInMenus = parseBool(val, gyroInMenus);
        else if (key == "gyro_invert_x") gyroInvertX = parseBool(val, gyroInvertX);
        else if (key == "gyro_invert_y") gyroInvertY = parseBool(val, gyroInvertY);
        else if (key == "stick_sensitivity") stickSensitivity = std::clamp(parseFloat(val, stickSensitivity), 0.5f, 3.0f);
        else if (key == "touch_gameplay_standard") touchGameplayStandard = parseBool(val, touchGameplayStandard);
        else if (key == "touch_gameplay_mania") touchGameplayMania = parseBool(val, touchGameplayMania);
        else if (key == "std_click1") stdClick1 = parseU64(val, stdClick1);
        else if (key == "std_click2") stdClick2 = parseU64(val, stdClick2);
        else if (key == "std_face_buttons_click") stdFaceButtonsClick = parseBool(val, stdFaceButtonsClick);
        else if (key == "cursor_scale") cursorScale = std::clamp(parseFloat(val, cursorScale), 0.6f, 1.8f);
        else if (key == "mania_scroll_speed") maniaScrollSpeed = std::clamp(parseInt(val, maniaScrollSpeed), 10, 40);
        else if (key == "mania_upscroll") maniaUpscroll = parseBool(val, maniaUpscroll);
        else if (key == "master_volume") masterVolume = std::clamp(parseInt(val, masterVolume), 0, 100);
        else if (key == "music_volume") musicVolume = std::clamp(parseInt(val, musicVolume), 0, 100);
        else if (key == "effects_volume") effectsVolume = std::clamp(parseInt(val, effectsVolume), 0, 100);
        else if (key == "audio_offset_ms") audioOffsetMs = std::clamp(parseInt(val, audioOffsetMs), -150, 150);
        else if (key == "background_dim") backgroundDim = std::clamp(parseInt(val, backgroundDim), 0, 100);
        else if (key == "show_fps") showFps = parseBool(val, showFps);
        else if (key == "language") {
            if (val == "es" || val == "en" || val == "auto") language = val;
        }
        else if (key == "active_skin" && !val.empty()) activeSkin = val;
        else if (key.rfind("mania_keys_", 0) == 0 && key.size() == 13 && key[12] == 'k') {
            int k = key[11] - '0';
            if (k >= 1 && k <= 9) {
                std::vector<uint64_t> parsed;
                std::stringstream ss(val);
                std::string tok;
                while (std::getline(ss, tok, ',')) {
                    tok = trim(tok);
                    if (!tok.empty()) parsed.push_back(parseU64(tok, 0));
                }
                if (static_cast<int>(parsed.size()) == k) {
                    maniaBindings[k] = std::move(parsed);
                }
            }
        }
    }
    Logger::info("Config loaded: gyro=%d sens=%.2f maniaSpeed=%d", gyroEnabled ? 1 : 0, gyroSensitivity, maniaScrollSpeed);
}

bool Config::save(const std::string& path) const {
    auto pos = path.find_last_of('/');
    if (pos != std::string::npos) {
        Logger::ensureDirRecursive(path.substr(0, pos));
    }
    FILE* f = fopen(path.c_str(), "w");
    if (!f) {
        Logger::error("Failed to save config to %s", path.c_str());
        return false;
    }

    fprintf(f, "# osu!lazer NX configuration\n");
    fprintf(f, "gyro_enabled=%d\n", gyroEnabled ? 1 : 0);
    fprintf(f, "gyro_sensitivity=%.2f\n", gyroSensitivity);
    fprintf(f, "gyro_in_menus=%d\n", gyroInMenus ? 1 : 0);
    fprintf(f, "gyro_invert_x=%d\n", gyroInvertX ? 1 : 0);
    fprintf(f, "gyro_invert_y=%d\n", gyroInvertY ? 1 : 0);
    fprintf(f, "stick_sensitivity=%.2f\n", stickSensitivity);
    fprintf(f, "touch_gameplay_standard=%d\n", touchGameplayStandard ? 1 : 0);
    fprintf(f, "touch_gameplay_mania=%d\n", touchGameplayMania ? 1 : 0);
    fprintf(f, "std_click1=%llu\n", static_cast<unsigned long long>(stdClick1));
    fprintf(f, "std_click2=%llu\n", static_cast<unsigned long long>(stdClick2));
    fprintf(f, "std_face_buttons_click=%d\n", stdFaceButtonsClick ? 1 : 0);
    fprintf(f, "cursor_scale=%.2f\n", cursorScale);
    fprintf(f, "mania_scroll_speed=%d\n", maniaScrollSpeed);
    fprintf(f, "mania_upscroll=%d\n", maniaUpscroll ? 1 : 0);
    for (int k = 1; k <= 9; ++k) {
        fprintf(f, "mania_keys_%dk=", k);
        for (size_t i = 0; i < maniaBindings[k].size(); ++i) {
            if (i > 0) fputc(',', f);
            fprintf(f, "%llu", static_cast<unsigned long long>(maniaBindings[k][i]));
        }
        fputc('\n', f);
    }
    fprintf(f, "master_volume=%d\n", masterVolume);
    fprintf(f, "music_volume=%d\n", musicVolume);
    fprintf(f, "effects_volume=%d\n", effectsVolume);
    fprintf(f, "audio_offset_ms=%d\n", audioOffsetMs);
    fprintf(f, "background_dim=%d\n", backgroundDim);
    fprintf(f, "show_fps=%d\n", showFps ? 1 : 0);
    fprintf(f, "language=%s\n", language.c_str());
    fprintf(f, "active_skin=%s\n", activeSkin.c_str());
    fclose(f);
    return true;
}

} // namespace osu::core
