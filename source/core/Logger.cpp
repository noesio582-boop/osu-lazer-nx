#include "core/Logger.hpp"

#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#include <unistd.h>

namespace osu::core {

namespace {
FILE* g_logFile = nullptr;
std::string g_logPath;
} // namespace

bool Logger::ensureDirRecursive(const std::string& path) {
    if (path.empty()) return false;
    std::string current;
    current.reserve(path.size());

    size_t i = 0;
    auto colon = path.find(":/");
    if (colon != std::string::npos) {
        current = path.substr(0, colon + 2);
        i = colon + 2;
    } else if (path[0] == '/') {
        current = "/";
        i = 1;
    }

    while (i <= path.size()) {
        size_t slash = path.find('/', i);
        if (slash == std::string::npos) slash = path.size();
        if (slash > i) {
            current += path.substr(i, slash - i);
            mkdir(current.c_str(), 0777);
        }
        if (slash < path.size()) {
            current += '/';
        }
        i = slash + 1;
    }

    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

void Logger::init(const std::string& path) {
    g_logPath = path;
    auto pos = path.find_last_of('/');
    if (pos != std::string::npos) {
        ensureDirRecursive(path.substr(0, pos));
    }
    if (g_logFile) {
        fclose(g_logFile);
        g_logFile = nullptr;
    }
    g_logFile = fopen(path.c_str(), "w");
    info("Logger initialized: %s", path.c_str());
}

static void writeLog(const char* level, const char* fmt, va_list args) {
    time_t now = time(nullptr);
    struct tm tmbuf{};
    localtime_r(&now, &tmbuf);

    char msg[1024];
    vsnprintf(msg, sizeof(msg), fmt, args);

    if (g_logFile) {
        fprintf(g_logFile, "[%02d:%02d:%02d] [%s] %s\n",
                tmbuf.tm_hour, tmbuf.tm_min, tmbuf.tm_sec, level, msg);
        fflush(g_logFile);
    }
    fprintf(stdout, "[%s] %s\n", level, msg);
}

void Logger::log(const char* level, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(level, fmt, args);
    va_end(args);
}

void Logger::info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog("INFO", fmt, args);
    va_end(args);
}

void Logger::warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog("WARN", fmt, args);
    va_end(args);
}

void Logger::error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog("ERROR", fmt, args);
    va_end(args);
}

void Logger::close() {
    if (g_logFile) {
        info("Logger closing cleanly.");
        fclose(g_logFile);
        g_logFile = nullptr;
    }
}

} // namespace osu::core
