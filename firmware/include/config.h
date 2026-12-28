#pragma once

#include <stddef.h>
#include <stdint.h>
#include "version.h"

#if __has_include("secrets.h")
#include "secrets.h"
#define NAMAA_HAS_SECRETS 1
#else
#define NAMAA_HAS_SECRETS 0
#define WIFI_SSID     ""
#define WIFI_PASSWORD ""
#endif

#ifndef OTA_PASSWORD
#define OTA_PASSWORD       ""
#endif

#ifndef SETUP_AP_PASSWORD
#define SETUP_AP_PASSWORD  ""
#endif

constexpr char     GITHUB_OTA_REPO[]             = "jauhark/namaa";
constexpr char     CLOUD_OTA_MANIFEST_URL[]      = "https://github.com/jauhark/namaa/releases/latest/download/manifest.json";
constexpr uint32_t CLOUD_OTA_BOOT_DELAY_MS       = 30000UL;                    // First cloud check 30 s after Wi-Fi up
constexpr uint32_t CLOUD_OTA_POLL_INTERVAL_MS    = 6UL * 60UL * 60UL * 1000UL; // Re-check every 6 hours

constexpr char     MDNS_HOSTNAME[]               = "namaa";        // http://namaa.local/
constexpr char     SETUP_AP_SSID[]               = "NAMAA-Setup";  // Fallback SoftAP SSID
constexpr uint16_t HTTP_PORT                     = 80;
constexpr uint32_t SERIAL_BAUD                   = 115200;
constexpr long     NTP_GMT_OFFSET_SEC            = 19800L;         // UTC+5:30 (IST) for Serial; JSONL stores UTC epoch
constexpr uint32_t WIFI_RETRY_INTERVAL_MS        = 15000;
constexpr uint32_t WIFI_STA_FALLBACK_TIMEOUT_MS  = 25000;          // Enter Setup AP if STA fails at boot
constexpr uint8_t  WIFI_MAX_RETRIES_BEFORE_RESET = 5;              // Self-reset after 5 failed reconnects (~75 s)
constexpr uint32_t WIFI_HEALTH_CHECK_INTERVAL_MS = 60000;          // Active gateway/DNS probe every 60 s
constexpr uint8_t  WIFI_HEALTH_MAX_FAILURES      = 3;              // Self-reset after 3 failed probes (~3 min)
constexpr uint32_t WIFI_SETUP_AP_RETRY_MS        = 300000;         // Auto-retry STA from idle Setup AP every 5 min
constexpr uint32_t SETUP_BUTTON_HOLD_MS          = 4000;           // Hold FLASH (GPIO0) 4 s for Setup AP
constexpr uint32_t DHT_READ_INTERVAL_MS          = 2500;           // DHT22 requires >= 2 s between reads

// Shared EEPROM layout (survives LittleFS uploadfs & self-reset)
constexpr size_t   EEPROM_TOTAL_SIZE             = 256;
constexpr int      EEPROM_WIFI_ADDR              = 0;              // Bytes 0..127
constexpr int      EEPROM_STATE_ADDR             = 128;            // Bytes 128..255

// Independent per-pin hardware-timer PWM settings (via core_esp8266_waveform)
constexpr uint32_t LED_PWM_FREQ_HZ               = 1000;           // 1 kHz: flicker-free LED dimming
constexpr uint32_t FAN_PWM_MIN_FREQ_HZ           = 30;             // 2-wire brushless fan min Hz
constexpr uint32_t FAN_PWM_MAX_FREQ_HZ           = 100;            // 2-wire brushless fan max Hz
constexpr uint32_t FAN_PWM_DEFAULT_FREQ_HZ       = 50;             // Default low-frequency fan PWM
