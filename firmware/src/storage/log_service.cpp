#include "log_service.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

namespace AppLog {
namespace {
constexpr size_t kTrimThreshold   = kMaxPersistedLines + 50;
constexpr char   kTempLogPath[]   = "/logs.tmp";
constexpr time_t kMinValidEpoch   = 1700000000L;  // Nov 2023+ confirms NTP sync

bool gFsReady = false;
size_t gLineCount = 0;

void appendEscapedJson(String& out, const char* text) {
    for (const char* p = text; *p != '\0'; ++p) {
        const char c = *p;
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<uint8_t>(c) >= 0x20) {
            out += c;
        }
    }
}

void trimToCapacity() {
    if (!gFsReady || gLineCount <= kMaxPersistedLines) {
        return;
    }

    File src = LittleFS.open(kLogFilePath, "r");
    if (!src) {
        return;
    }
    File dst = LittleFS.open(kTempLogPath, "w");
    if (!dst) {
        src.close();
        return;
    }

    const size_t skip = gLineCount - kMaxPersistedLines;
    size_t idx = 0;
    size_t kept = 0;
    while (src.available()) {
        String line = src.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) {
            continue;
        }
        if (idx >= skip) {
            dst.println(line);
            ++kept;
        }
        ++idx;
    }

    src.close();
    dst.close();

    LittleFS.remove(kLogFilePath);
    LittleFS.rename(kTempLogPath, kLogFilePath);
    gLineCount = kept;
}

void writeLog(LogCategory cat, const char* fmt, va_list args) {
    char msg[112];
    vsnprintf(msg, sizeof(msg), fmt, args);
    msg[sizeof(msg) - 1] = '\0';

    const uint32_t uptimeSec = millis() / 1000UL;
    const time_t nowEpoch = time(nullptr);
    const bool hasWallClock = (nowEpoch >= kMinValidEpoch);
    const char* tag = categoryName(cat);

    if (hasWallClock) {
        struct tm tmInfo{};
        localtime_r(&nowEpoch, &tmInfo);
        char tsBuf[20];
        strftime(tsBuf, sizeof(tsBuf), "%Y-%m-%d %H:%M:%S", &tmInfo);
        Serial.printf("[%s] [%s] %s\n", tsBuf, tag, msg);
    } else {
        Serial.printf("[%lus] [%s] %s\n", static_cast<unsigned long>(uptimeSec), tag, msg);
    }

    if (!gFsReady) {
        return;
    }

    String line;
    line.reserve(168);
    line += F("{\"t\":");
    line += String(uptimeSec);
    if (hasWallClock) {
        line += F(",\"ts\":");
        line += String(static_cast<unsigned long>(nowEpoch));
    }
    line += F(",\"c\":\"");
    line += tag;
    line += F("\",\"m\":\"");
    appendEscapedJson(line, msg);
    line += F("\"}");

    File f = LittleFS.open(kLogFilePath, "a");
    if (!f) {
        return;
    }
    f.println(line);
    f.close();
    ++gLineCount;

    if (gLineCount >= kTrimThreshold) {
        trimToCapacity();
    }
}
}  // namespace

void begin(bool fsReady) {
    gFsReady = fsReady;
    gLineCount = 0;
    if (!gFsReady || !LittleFS.exists(kLogFilePath)) {
        return;
    }

    File f = LittleFS.open(kLogFilePath, "r");
    if (!f) {
        return;
    }
    while (f.available()) {
        if (f.read() == '\n') {
            ++gLineCount;
        }
    }
    f.close();

    if (gLineCount > kMaxPersistedLines) {
        trimToCapacity();
    }
}

void boot(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::BOOT, fmt, args);
    va_end(args);
}

void reset(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::RESET, fmt, args);
    va_end(args);
}

void user(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::USER, fmt, args);
    va_end(args);
}

void net(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::NET, fmt, args);
    va_end(args);
}

void sensor(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::SENSOR, fmt, args);
    va_end(args);
}

void error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    writeLog(LogCategory::ERR, fmt, args);
    va_end(args);
}

size_t lineCount() {
    return gLineCount;
}

bool isPersistent() {
    return gFsReady;
}

void clear() {
    if (gFsReady) {
        LittleFS.remove(kLogFilePath);
        LittleFS.remove(kTempLogPath);
    }
    gLineCount = 0;
}

const char* categoryName(LogCategory cat) {
    switch (cat) {
        case LogCategory::BOOT:   return "BOOT";
        case LogCategory::RESET:  return "RESET";
        case LogCategory::USER:   return "USER";
        case LogCategory::NET:    return "NET";
        case LogCategory::SENSOR: return "SENSOR";
        case LogCategory::ERR:
        default:                  return "ERR";
    }
}
}  // namespace AppLog
