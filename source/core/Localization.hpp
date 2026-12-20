#pragma once

#include <string>

namespace osu::core {

enum class Lang {
    ES,
    EN
};

class Localization {
public:
    static void initFromConsole();
    static void applySetting(const std::string& pref); // "auto", "es", "en"
    static Lang current();
    static Lang consoleDefault();
    static bool isEnglish();
    static const char* text(const char* es, const char* en);
};

inline const char* L(const char* es, const char* en) {
    return Localization::text(es, en);
}

} // namespace osu::core
