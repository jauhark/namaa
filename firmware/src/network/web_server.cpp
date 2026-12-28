#include "web_server.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include "storage/log_service.h"
#include "pins.h"

namespace {
bool resolveStateArg(const ESP8266WebServer& server, bool currentState) {
    if (!server.hasArg("state")) {
        return !currentState;
    }
    String arg = server.arg("state");
    arg.toLowerCase();
    if (arg == "on" || arg == "1" || arg == "true") {
        return true;
    }
    if (arg == "off" || arg == "0" || arg == "false") {
        return false;
    }
    return !currentState;
}

String jsonEscape(const String& input) {
    String out;
    out.reserve(input.length() + 4);
    for (size_t i = 0; i < input.length(); ++i) {
        const char c = input[i];
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<uint8_t>(c) >= 0x20) {
            out += c;
        }
    }
    return out;
}
}  // namespace

WebServer::WebServer(PwmOutputService& growLed,
                     PwmOutputService& fanPwm,
                     RelayService& pumpRelay,
                     WifiManager& wifi,
                     const DhtService& dht,
                     const OtaService& ota,
                     CloudOtaService& cloudOta,
                     bool fsReady,
                     uint16_t selfResetCount,
                     std::function<void()> onCommActivity)
    : growLed_(growLed),
      fanPwm_(fanPwm),
      pumpRelay_(pumpRelay),
      wifi_(wifi),
      dht_(dht),
      ota_(ota),
      cloudOta_(cloudOta),
      fsReady_(fsReady),
      selfResetCount_(selfResetCount),
      onCommActivity_(onCommActivity) {}

void WebServer::notifyActivity() {
    if (onCommActivity_) {
        onCommActivity_();
    }
}

void WebServer::begin() {
    // JSON API routes
    server_.on("/api/status", HTTP_GET, [this]() { notifyActivity(); handleStatus(); });
    server_.on("/api/pins", HTTP_GET, [this]() { notifyActivity(); handlePins(); });
    server_.on("/api/dht/history", HTTP_GET, [this]() { notifyActivity(); handleDhtHistory(); });
    server_.on("/api/grow-led", HTTP_POST, [this]() { notifyActivity(); handleGrowLed(); });
    server_.on("/api/fan", HTTP_POST, [this]() { notifyActivity(); handleFan(); });
    server_.on("/api/relay", HTTP_POST, [this]() { notifyActivity(); handleRelay(); });
    server_.on("/api/wifi/scan", HTTP_GET, [this]() { notifyActivity(); handleWifiScan(); });
    server_.on("/api/wifi", HTTP_POST, [this]() { notifyActivity(); handleWifiSave(); });
    server_.on("/api/ota/check", HTTP_POST, [this]() { notifyActivity(); handleOtaCheck(); });
    server_.on("/api/ota/install", HTTP_POST, [this]() { notifyActivity(); handleOtaInstall(); });
    server_.on("/api/logs", HTTP_GET, [this]() { notifyActivity(); handleLogs(); });
    server_.on("/api/logs/clear", HTTP_POST, [this]() { notifyActivity(); handleLogsClear(); });

    // Static web UI routes served from firmware/data/ via LittleFS
    server_.on("/", HTTP_GET, [this]() { notifyActivity(); handleRoot(); });
    if (fsReady_) {
        server_.serveStatic("/css/", LittleFS, "/css/", "max-age=86400");
        server_.serveStatic("/js/", LittleFS, "/js/", "max-age=86400");
    }

    server_.onNotFound([this]() { handleNotFound(); });
    server_.begin();
    AppLog::net("HTTP server listening on port %u", HTTP_PORT);
}

void WebServer::update() {
    server_.handleClient();
}

void WebServer::handleRoot() {
    if (!fsReady_ || !LittleFS.exists("/index.html")) {
        server_.send(503,
                     F("text/plain"),
                     F("Web UI not found in LittleFS. Run: pio run -t uploadfs"));
        return;
    }

    File file = LittleFS.open("/index.html", "r");
    if (!file) {
        server_.send(500, F("text/plain"), F("Failed to open /index.html"));
        return;
    }

    server_.streamFile(file, F("text/html; charset=utf-8"));
    file.close();
}

void WebServer::handleStatus() {
    const DhtReading& r = dht_.reading();
    const CloudOtaStatus& cota = cloudOta_.status();

    // Cache LittleFS.info() for 30 s so status polls never walk Flash metadata every 3 s
    const uint32_t now = millis();
    if (fsReady_ && (lastFsInfoMs_ == 0 || (now - lastFsInfoMs_) >= 30000UL)) {
        FSInfo fsInfo{};
        if (LittleFS.info(fsInfo)) {
            cachedFsUsed_ = fsInfo.usedBytes;
            cachedFsTotal_ = fsInfo.totalBytes;
        }
        lastFsInfoMs_ = now;
    }

    String json;
    json.reserve(768);
    json += F("{\"grow_led_pct\":");
    json += String(growLed_.percent());
    json += F(",\"fan_pct\":");
    json += String(fanPwm_.percent());
    json += F(",\"fan_freq_hz\":");
    json += String(fanPwm_.frequencyHz());
    json += F(",\"fan_pwm_en\":");
    json += fanPwm_.isPwmEnabled() ? F("true") : F("false");
    json += F(",\"pump_on\":");
    json += pumpRelay_.isOn() ? F("true") : F("false");
    json += F(",\"wifi_mode\":\"");
    json += wifi_.isApMode() ? F("ap") : F("sta");
    json += F("\",\"ssid\":\"");
    json += jsonEscape(wifi_.currentSsid());
    json += F("\",\"ota_ready\":");
    json += ota_.isReady() ? F("true") : F("false");
    json += F(",\"fw_version\":\"");
    json += FIRMWARE_VERSION;
    json += F("\",\"fs_version\":\"");
    json += FILESYSTEM_VERSION;
    json += F("\",\"cloud_ota\":{\"state\":\"");
    json += cloudOta_.stateName();
    json += F("\",\"repo\":\"");
    json += GITHUB_OTA_REPO;
    json += F("\",\"latest_fw\":\"");
    json += jsonEscape(cota.latestFwVersion);
    json += F("\",\"update_available\":");
    json += cota.updateAvailable ? F("true") : F("false");
    json += F(",\"error\":\"");
    json += jsonEscape(cota.lastError);
    json += F("\"},\"self_resets\":");
    json += String(selfResetCount_);
    json += F(",\"ip\":\"");
    json += wifi_.ipAddress();
    json += F("\",\"rssi\":");
    json += String(wifi_.rssi());
    json += F(",\"uptime_s\":");
    json += String(millis() / 1000UL);
    json += F(",\"free_heap\":");
    json += String(ESP.getFreeHeap());
    json += F(",\"memory\":{\"heap_free\":");
    json += String(ESP.getFreeHeap());
    json += F(",\"heap_total\":81920,\"heap_max_block\":");
    json += String(ESP.getMaxFreeBlockSize());
    json += F(",\"heap_frag_pct\":");
    json += String(ESP.getHeapFragmentation());
    json += F(",\"sketch_used\":");
    json += String(ESP.getSketchSize());
    json += F(",\"sketch_free\":");
    json += String(ESP.getFreeSketchSpace());
    json += F(",\"flash_chip_size\":");
    json += String(ESP.getFlashChipRealSize());
    json += F(",\"fs_used\":");
    json += String(cachedFsUsed_);
    json += F(",\"fs_total\":");
    json += String(cachedFsTotal_);
    json += F("},\"dht\":{\"ok\":");
    json += r.valid ? F("true") : F("false");
    if (r.valid) {
        json += F(",\"temp_c\":");
        json += String(r.tempC, 1);
        json += F(",\"humidity_pct\":");
        json += String(r.humidityPct, 1);
    } else {
        json += F(",\"temp_c\":null,\"humidity_pct\":null");
    }
    json += F("}}");

    server_.send(200, F("application/json"), json);
}

void WebServer::handlePins() {
    String json;
    json.reserve(1024);
    json += F("{\"gpio\":[");
    json += F("{\"pin\":\"D1\",\"gpio\":");
    json += String(PIN_LED_PWM);
    json += F(",\"device\":\"Grow Light (L298N Ch B / IN4)\",\"role\":\"PWM Output · 1 kHz\",\"notes\":\"LED+ on OUT4, LED- on OUT3, IN3=GND, ENB jumper ON\",\"key\":\"grow_led\",\"status\":\"active\"},");

    json += F("{\"pin\":\"D2\",\"gpio\":");
    json += String(PIN_FAN_PWM);
    json += F(",\"device\":\"Cooling Fan (L298N Ch A / IN1)\",\"role\":\"Low-Freq PWM · 30-100 Hz / Direct\",\"notes\":\"12 V 2-wire brushless: Fan+ on OUT1, Fan- on GND, ENA ON\",\"key\":\"fan\",\"status\":\"active\"},");

    json += F("{\"pin\":\"D5\",\"gpio\":");
    json += String(PIN_DHT22);
    json += F(",\"device\":\"DHT22 Air T/RH (DAT)\",\"role\":\"Digital Sensor\",\"notes\":\"Powered from 3V3 + GND; 2.5 s polling\",\"key\":\"dht\",\"status\":\"active\"},");

    json += F("{\"pin\":\"D6\",\"gpio\":");
    json += String(PIN_PUMP_RELAY);
    json += F(",\"device\":\"Water Pump (Relay CH1 / IN1)\",\"role\":\"Active-LOW Relay\",\"notes\":\"230 V AC on COM/NO; JD-VCC=5V, Logic VCC=3V3 (CH2-CH4 spare)\",\"key\":\"pump\",\"status\":\"active\"},");

    json += F("{\"pin\":\"D4\",\"gpio\":");
    json += String(PIN_ONBOARD_LED);
    json += F(",\"device\":\"Onboard Status LED\",\"role\":\"System Indicator\",\"notes\":\"Wi-Fi status blinks, comm activity & OTA flicker (automatic)\",\"key\":\"\",\"status\":\"internal\"},");

    json += F("{\"pin\":\"D3\",\"gpio\":0,\"device\":\"Onboard FLASH Button\",\"role\":\"Internal Input\",\"notes\":\"Hold 4 s after boot to open NAMAA-Setup AP\",\"key\":\"flash\",\"status\":\"internal\"},");
    json += F("{\"pin\":\"D0\",\"gpio\":16,\"device\":\"Unassigned\",\"role\":\"Free\",\"notes\":\"Available digital output (RTC GPIO)\",\"key\":\"\",\"status\":\"free\"},");
    json += F("{\"pin\":\"D7\",\"gpio\":13,\"device\":\"Unassigned\",\"role\":\"Free\",\"notes\":\"Available general-purpose I/O\",\"key\":\"\",\"status\":\"free\"},");
    json += F("{\"pin\":\"A0\",\"gpio\":17,\"device\":\"Analog Input (ADC0)\",\"role\":\"Free\",\"notes\":\"Optional VIN or 12 V voltage monitor via series resistor\",\"key\":\"\",\"status\":\"free\"},");
    json += F("{\"pin\":\"D8\",\"gpio\":15,\"device\":\"Boot-Strapping Pin\",\"role\":\"Unused (Protected)\",\"notes\":\"Kept free to guarantee reliable boot & flashing\",\"key\":\"\",\"status\":\"protected\"}");

    json += F("],\"power\":[");
    json += F("{\"pin\":\"VIN\",\"rail\":\"+5.00 V\",\"source\":\"XL4015 Buck OUT+\",\"notes\":\"Feeds onboard AMS1117-3.3 regulator (behind USB Schottky diode)\"},");
    json += F("{\"pin\":\"3V3\",\"rail\":\"+3.30 V\",\"source\":\"Onboard LDO Output\",\"notes\":\"Powers DHT22 VCC & Relay opto-logic VCC (JD-VCC jumper removed)\"},");
    json += F("{\"pin\":\"GND\",\"rail\":\"0 V\",\"source\":\"Common Star Ground\",\"notes\":\"Shared with XL4015 GND, L298N GND, Fan- & DHT22 GND (leave Relay logic GND open)\"}");
    json += F("]}");

    server_.send(200, F("application/json"), json);
}

void WebServer::handleDhtHistory() {
    const size_t count = dht_.historyCount();

    String json;
    json.reserve(64 + count * 24);
    json += F("{\"now_s\":");
    json += String(millis() / 1000UL);
    json += F(",\"samples\":[");

    for (size_t i = 0; i < count; ++i) {
        const DhtSample s = dht_.historyAt(i);
        if (i > 0) {
            json += ',';
        }
        json += '[';
        json += String(s.uptimeSec);
        json += ',';
        json += String(static_cast<float>(s.tempTenths) * 0.1f, 1);
        json += ',';
        json += String(static_cast<float>(s.humTenths) * 0.1f, 1);
        json += ']';
    }

    json += F("]}");
    server_.send(200, F("application/json"), json);
}

void WebServer::handleGrowLed() {
    if (!server_.hasArg("pct")) {
        server_.send(400, F("application/json"), F("{\"error\":\"missing_pct\"}"));
        return;
    }

    const int rawPct = constrain(server_.arg("pct").toInt(), 0, 100);
    growLed_.setPercent(static_cast<uint8_t>(rawPct));
    AppLog::user("Grow Light PWM -> %u%%", growLed_.percent());

    String json = F("{\"grow_led_pct\":");
    json += String(growLed_.percent());
    json += '}';
    server_.send(200, F("application/json"), json);
}

void WebServer::handleFan() {
    const bool hasPct = server_.hasArg("pct");
    const bool hasFreq = server_.hasArg("freq");
    const bool hasPwm = server_.hasArg("pwm");
    if (!hasPct && !hasFreq && !hasPwm) {
        server_.send(400, F("application/json"), F("{\"error\":\"missing_fan_param\"}"));
        return;
    }

    if (hasPwm) {
        String p = server_.arg("pwm");
        p.toLowerCase();
        const bool enablePwm = (p == "1" || p == "true" || p == "on");
        fanPwm_.setPwmEnabled(enablePwm);
    }

    if (hasFreq) {
        const long rawFreq = server_.arg("freq").toInt();
        const uint32_t clampedFreq = static_cast<uint32_t>(
            constrain(rawFreq,
                      static_cast<long>(fanPwm_.minFrequencyHz()),
                      static_cast<long>(fanPwm_.maxFrequencyHz())));
        fanPwm_.setFrequencyHz(clampedFreq);
    }

    if (hasPct) {
        const int rawPct = constrain(server_.arg("pct").toInt(), 0, 100);
        fanPwm_.setPercent(static_cast<uint8_t>(rawPct));
    }

    AppLog::user("Cooling Fan -> %u%% (%s, %lu Hz)",
                 fanPwm_.percent(),
                 fanPwm_.isPwmEnabled() ? "PWM" : "Direct DC",
                 static_cast<unsigned long>(fanPwm_.frequencyHz()));

    String json = F("{\"fan_pct\":");
    json += String(fanPwm_.percent());
    json += F(",\"fan_freq_hz\":");
    json += String(fanPwm_.frequencyHz());
    json += F(",\"fan_pwm_en\":");
    json += fanPwm_.isPwmEnabled() ? F("true") : F("false");
    json += '}';
    server_.send(200, F("application/json"), json);
}

void WebServer::handleRelay() {
    if (!server_.hasArg("ch")) {
        server_.send(400, F("application/json"), F("{\"error\":\"missing_ch\"}"));
        return;
    }

    String ch = server_.arg("ch");
    ch.toLowerCase();

    if (ch != "pump" && ch != "1" && ch != "ch1") {
        server_.send(400, F("application/json"), F("{\"error\":\"unknown_ch\"}"));
        return;
    }

    pumpRelay_.set(resolveStateArg(server_, pumpRelay_.isOn()));
    AppLog::user("Water Pump (CH1/GPIO%u) -> %s",
                 pumpRelay_.pin(),
                 pumpRelay_.isOn() ? "ON" : "OFF");

    String json = F("{\"ch\":\"pump\",\"on\":");
    json += pumpRelay_.isOn() ? F("true") : F("false");
    json += '}';
    server_.send(200, F("application/json"), json);
}

void WebServer::handleWifiScan() {
    const int n = WiFi.scanNetworks(false, false);
    String json;
    json.reserve(512);
    json += F("{\"networks\":[");

    int emitted = 0;
    for (int i = 0; i < n && emitted < 15; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) {
            continue;
        }
        bool duplicate = false;
        for (int j = 0; j < i; ++j) {
            if (WiFi.SSID(j) == ssid) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) {
            continue;
        }

        if (emitted > 0) {
            json += ',';
        }
        json += F("{\"ssid\":\"");
        json += jsonEscape(ssid);
        json += F("\",\"rssi\":");
        json += String(WiFi.RSSI(i));
        json += F(",\"secure\":");
        json += (WiFi.encryptionType(i) == ENC_TYPE_NONE) ? F("false") : F("true");
        json += '}';
        ++emitted;
    }

    WiFi.scanDelete();
    json += F("]}");
    server_.send(200, F("application/json"), json);
}

void WebServer::handleWifiSave() {
    if (!server_.hasArg("ssid")) {
        server_.send(400, F("application/json"), F("{\"error\":\"missing_ssid\"}"));
        return;
    }

    String ssid = server_.arg("ssid");
    ssid.trim();
    const String password = server_.hasArg("password") ? server_.arg("password") : String("");

    if (!wifi_.saveCredentialsAndReboot(ssid, password)) {
        server_.send(400, F("application/json"), F("{\"error\":\"invalid_credentials\"}"));
        return;
    }

    String json = F("{\"ok\":true,\"rebooting\":true,\"ssid\":\"");
    json += jsonEscape(ssid);
    json += F("\"}");
    server_.send(200, F("application/json"), json);
}

void WebServer::handleOtaCheck() {
    if (!wifi_.isConnected()) {
        server_.send(503, F("application/json"), F("{\"error\":\"wifi_offline\"}"));
        return;
    }
    const bool autoInstall = server_.hasArg("install") && server_.arg("install") == "1";
    cloudOta_.requestCheck(autoInstall);
    server_.send(202, F("application/json"), F("{\"ok\":true,\"status\":\"checking\"}"));
}

void WebServer::handleOtaInstall() {
    if (!wifi_.isConnected()) {
        server_.send(503, F("application/json"), F("{\"error\":\"wifi_offline\"}"));
        return;
    }
    cloudOta_.requestInstall();
    server_.send(202, F("application/json"), F("{\"ok\":true,\"status\":\"updating\"}"));
}

void WebServer::handleLogs() {
    // Stream /logs.jsonl chunk-by-chunk so up to 500 persisted logs use <1 KB RAM
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, F("application/json"), "");

    String header;
    header.reserve(160);
    header += F("{\"reset_reason\":\"");
    header += jsonEscape(ESP.getResetReason());
    header += F("\",\"self_resets\":");
    header += String(selfResetCount_);
    header += F(",\"max_entries\":");
    header += String(AppLog::kMaxPersistedLines);
    header += F(",\"entries\":[");
    server_.sendContent(header);

    if (fsReady_ && LittleFS.exists(AppLog::kLogFilePath)) {
        File f = LittleFS.open(AppLog::kLogFilePath, "r");
        if (f) {
            bool first = true;
            String chunk;
            chunk.reserve(512);
            while (f.available()) {
                String line = f.readStringUntil('\n');
                line.trim();
                if (line.length() < 2 || line[0] != '{') {
                    continue;
                }
                if (!first) {
                    chunk += ',';
                }
                first = false;
                chunk += line;
                if (chunk.length() >= 420) {
                    server_.sendContent(chunk);
                    chunk = "";
                    yield();
                }
            }
            if (chunk.length() > 0) {
                server_.sendContent(chunk);
            }
            f.close();
        }
    }

    server_.sendContent(F("]}"));
    server_.sendContent("");
}

void WebServer::handleLogsClear() {
    AppLog::clear();
    AppLog::user("Logs cleared by user");
    lastFsInfoMs_ = 0;  // Refresh LittleFS usage on next status poll
    server_.send(200, F("application/json"), F("{\"ok\":true}"));
}

void WebServer::handleNotFound() {
    server_.send(404, F("application/json"), F("{\"error\":\"not_found\"}"));
}
