#include "core/Localization.hpp"
#include "core/Logger.hpp"

#include <switch.h>

namespace osu::core {

namespace {
Lang g_consoleDefault = Lang::EN;
Lang g_current = Lang::EN;
} // namespace

void Localization::initFromConsole() {
    g_consoleDefault = Lang::EN;
    Result rc = setInitialize();
    if (R_SUCCEEDED(rc)) {
        u64 code = 0;
        if (R_SUCCEEDED(setGetSystemLanguage(&code))) {
            SetLanguage sysLang = SetLanguage_ENUS;
            if (R_SUCCEEDED(setMakeLanguage(code, &sysLang))) {
                if (sysLang == SetLanguage_ES || sysLang == SetLanguage_ES419) {
                    g_consoleDefault = Lang::ES;
                } else {
                    g_consoleDefault = Lang::EN;
                }
                Logger::info("Console system language detected: sysLang=%d -> %s",
                             static_cast<int>(sysLang),
                             g_consoleDefault == Lang::ES ? "ES" : "EN");
            }
        }
        setExit();
    } else {
        Logger::warn("setInitialize failed (rc=0x%x); defaulting language to EN.", rc);
    }
    g_current = g_consoleDefault;
}

void Localization::applySetting(const std::string& pref) {
    if (pref == "es" || pref == "ES") {
        g_current = Lang::ES;
    } else if (pref == "en" || pref == "EN") {
        g_current = Lang::EN;
    } else {
        g_current = g_consoleDefault;
    }
}

Lang Localization::current() {
    return g_current;
}

Lang Localization::consoleDefault() {
    return g_consoleDefault;
}

bool Localization::isEnglish() {
    return g_current == Lang::EN;
}

const char* Localization::text(const char* es, const char* en) {
    return (g_current == Lang::EN) ? en : es;
}

} // namespace osu::core
