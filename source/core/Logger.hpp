#pragma once

#include <string>

namespace osu::core {

class Logger {
public:
    static void init(const std::string& path = "sdmc:/switch/osu-lazer-nx/debug.log");
    static void log(const char* level, const char* fmt, ...);
    static void info(const char* fmt, ...);
    static void warn(const char* fmt, ...);
    static void error(const char* fmt, ...);
    static void close();
    static bool ensureDirRecursive(const std::string& path);
};

} // namespace osu::core
