#pragma once

#include <stddef.h>
#include <stdint.h>

enum class LogCategory : uint8_t {
    BOOT = 0,   // Power-on & normal startup
    RESET,      // Self-reset watchdog, OTA reboot, abnormal reset
    USER,       // User controls (LED, Fan, Pump, Wi-Fi save, Clear)
    NET,        // Wi-Fi connect/disconnect, mDNS, Setup AP
    SENSOR,     // DHT22 online / offline
    ERR         // Errors & failures
};

namespace AppLog {
constexpr size_t kMaxPersistedLines = 500;
constexpr char   kLogFilePath[]     = "/logs.jsonl";

// Must be called after LittleFS.begin()
void begin(bool fsReady);

void boot(const char* fmt, ...)   __attribute__((format(printf, 1, 2)));
void reset(const char* fmt, ...)  __attribute__((format(printf, 1, 2)));
void user(const char* fmt, ...)   __attribute__((format(printf, 1, 2)));
void net(const char* fmt, ...)    __attribute__((format(printf, 1, 2)));
void sensor(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void error(const char* fmt, ...)  __attribute__((format(printf, 1, 2)));

size_t lineCount();
bool isPersistent();
void clear();
const char* categoryName(LogCategory cat);
}  // namespace AppLog
