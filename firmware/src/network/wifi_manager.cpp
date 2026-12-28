#include "wifi_manager.h"

#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <string.h>
#include <time.h>
#include "config.h"
#include "storage/log_service.h"

namespace {
constexpr uint8_t PIN_FLASH_BUTTON = 0;  // NodeMCU FLASH button (GPIO0, Active-LOW)

const char* statusReason(wl_status_t status) {
    switch (status) {
        case WL_NO_SSID_AVAIL:   return "SSID not found (check 2.4 GHz / SSID)";
        case WL_CONNECT_FAILED:  return "Connect failed (check password)";
        case WL_WRONG_PASSWORD:  return "Wrong password";
        case WL_CONNECTION_LOST: return "Connection lost";
        case WL_DISCONNECTED:    return "Disconnected";
        case WL_IDLE_STATUS:     return "Idle / scanning";
        default:                 return "Unknown";
    }
}
}  // namespace

WifiManager::WifiManager(std::function<void()> onBeforeSelfReset)
    : onBeforeSelfReset_(onBeforeSelfReset) {}

bool WifiManager::isConfigured() const {
    return strlen(creds_.ssid) > 0;
}

bool WifiManager::isConnected() const {
    return state_ == WifiState::CONNECTED;
}

bool WifiManager::isApMode() const {
    return state_ == WifiState::SETUP_AP;
}

WifiState WifiManager::state() const {
    return state_;
}

String WifiManager::currentSsid() const {
    if (state_ == WifiState::SETUP_AP) {
        return String(SETUP_AP_SSID);
    }
    return String(creds_.ssid);
}

String WifiManager::ipAddress() const {
    if (state_ == WifiState::SETUP_AP) {
        return WiFi.softAPIP().toString();
    }
    return isConnected() ? WiFi.localIP().toString() : String("0.0.0.0");
}

int32_t WifiManager::rssi() const {
    return isConnected() ? WiFi.RSSI() : 0;
}

void WifiManager::begin() {
    pinMode(PIN_FLASH_BUTTON, INPUT_PULLUP);
    store_.begin();

    if (store_.load(creds_)) {
        AppLog::net("Wi-Fi loaded from EEPROM: '%s'", creds_.ssid);
    } else if (strlen(WIFI_SSID) > 0) {
        strncpy(creds_.ssid, WIFI_SSID, sizeof(creds_.ssid) - 1);
        strncpy(creds_.password, WIFI_PASSWORD, sizeof(creds_.password) - 1);
        AppLog::net("Wi-Fi using secrets.h default: '%s'", creds_.ssid);
    } else {
        AppLog::net("No Wi-Fi credentials — launching Setup AP");
        enterSetupAp();
        return;
    }

    startSta();
}

void WifiManager::startSta() {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setSleepMode(WIFI_NONE_SLEEP);  // Keep radio awake for reliable ARP/mDNS/HTTP/OTA
    WiFi.setAutoReconnect(true);
    WiFi.persistent(false);
    WiFi.hostname(MDNS_HOSTNAME);

    state_ = WifiState::CONNECTING;
    reconnectFailures_ = 0;
    healthFailures_ = 0;
    bootConnectStartMs_ = millis();
    lastAttemptMs_ = bootConnectStartMs_;
    lastHealthCheckMs_ = bootConnectStartMs_;

    AppLog::net("STA connecting to '%s'...", creds_.ssid);
    WiFi.begin(creds_.ssid, creds_.password);
}

void WifiManager::enterSetupAp() {
    if (state_ == WifiState::SETUP_AP) {
        return;
    }
    WiFi.disconnect(false);
    WiFi.mode(WIFI_AP_STA);  // AP_STA allows WiFi.scanNetworks() while hosting Setup AP
    const char* apPass = (strlen(SETUP_AP_PASSWORD) >= 8) ? SETUP_AP_PASSWORD : nullptr;
    WiFi.softAP(SETUP_AP_SSID, apPass);
    state_ = WifiState::SETUP_AP;
    setupApEnteredMs_ = millis();

    AppLog::net("Setup AP '%s' active at http://%s/",
                SETUP_AP_SSID,
                WiFi.softAPIP().toString().c_str());
}

bool WifiManager::saveCredentialsAndReboot(const String& ssid, const String& password) {
    if (ssid.length() == 0 || ssid.length() >= sizeof(creds_.ssid) ||
        password.length() >= sizeof(creds_.password)) {
        return false;
    }

    if (!store_.save(ssid.c_str(), password.c_str())) {
        AppLog::error("Failed to save Wi-Fi credentials to EEPROM");
        return false;
    }

    strncpy(creds_.ssid, ssid.c_str(), sizeof(creds_.ssid) - 1);
    creds_.ssid[sizeof(creds_.ssid) - 1] = '\0';
    strncpy(creds_.password, password.c_str(), sizeof(creds_.password) - 1);
    creds_.password[sizeof(creds_.password) - 1] = '\0';

    AppLog::user("Saved Wi-Fi '%s' to EEPROM — rebooting", creds_.ssid);
    rebootPending_ = true;
    rebootAtMs_ = millis() + 800;
    return true;
}

void WifiManager::checkSetupButton() {
    if (state_ == WifiState::SETUP_AP) {
        return;
    }
    if (digitalRead(PIN_FLASH_BUTTON) == LOW) {
        if (buttonPressStartMs_ == 0) {
            buttonPressStartMs_ = millis();
        } else if ((millis() - buttonPressStartMs_) >= SETUP_BUTTON_HOLD_MS) {
            AppLog::user("FLASH button held 4 s — entering Setup AP");
            enterSetupAp();
        }
    } else {
        buttonPressStartMs_ = 0;
    }
}

bool WifiManager::isTargetSsidVisible() const {
    const int n = WiFi.scanNetworks(false, false);
    bool found = false;
    for (int i = 0; i < n; ++i) {
        if (WiFi.SSID(i) == creds_.ssid) {
            found = true;
            break;
        }
    }
    WiFi.scanDelete();
    return found;
}

bool WifiManager::isLinkHealthy() const {
    const IPAddress gw = WiFi.gatewayIP();
    if (gw != IPAddress(0, 0, 0, 0)) {
        WiFiClient probe;
        probe.setTimeout(1200);
        if (probe.connect(gw, 80) || probe.connect(gw, 53)) {
            probe.stop();
            return true;
        }
    }
    IPAddress resolved;
    return WiFi.hostByName("github.com", resolved) == 1;
}

void WifiManager::triggerSelfReset(const char* reason) {
    AppLog::reset("Auto-reset: %s — saving state", reason);
    if (onBeforeSelfReset_) {
        onBeforeSelfReset_();
    }
    delay(200);
    ESP.restart();
}

void WifiManager::update() {
    if (rebootPending_ && static_cast<int32_t>(millis() - rebootAtMs_) >= 0) {
        ESP.restart();
        return;
    }

    checkSetupButton();

    if (!isConfigured()) {
        return;
    }

    if (state_ == WifiState::SETUP_AP) {
        // Never stay stuck in Setup AP forever if router was briefly unavailable
        if (WiFi.softAPgetStationNum() == 0 &&
            (millis() - setupApEnteredMs_) >= WIFI_SETUP_AP_RETRY_MS) {
            AppLog::net("Setup AP idle 5 min — retrying STA '%s'", creds_.ssid);
            startSta();
        }
        return;
    }

    const wl_status_t rawStatus = WiFi.status();
    const bool nowConnected = (rawStatus == WL_CONNECTED);

    if (nowConnected) {
        if (state_ != WifiState::CONNECTED) {
            state_ = WifiState::CONNECTED;
            hasEverConnected_ = true;
            reconnectFailures_ = 0;
            healthFailures_ = 0;
            lastHealthCheckMs_ = millis();
            AppLog::net("Wi-Fi connected: http://%s/ (RSSI %d dBm)",
                        WiFi.localIP().toString().c_str(),
                        WiFi.RSSI());
            if (!mdnsStarted_ && MDNS.begin(MDNS_HOSTNAME)) {
                MDNS.addService("http", "tcp", HTTP_PORT);
                mdnsStarted_ = true;
                AppLog::net("mDNS ready at http://%s.local/", MDNS_HOSTNAME);
            }
            if (!ntpStarted_) {
                configTime(NTP_GMT_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
                ntpStarted_ = true;
                AppLog::net("NTP time sync started");
            }
        }
        if (mdnsStarted_) {
            MDNS.update();
        }

        // Active zombie-link watchdog: catches WL_CONNECTED with dead ARP/gateway
        if ((millis() - lastHealthCheckMs_) >= WIFI_HEALTH_CHECK_INTERVAL_MS) {
            lastHealthCheckMs_ = millis();
            if (isLinkHealthy()) {
                healthFailures_ = 0;
            } else {
                ++healthFailures_;
                AppLog::net("Wi-Fi health probe failed (%u/%u)",
                            healthFailures_,
                            WIFI_HEALTH_MAX_FAILURES);
                if (healthFailures_ >= WIFI_HEALTH_MAX_FAILURES) {
                    triggerSelfReset("Wi-Fi zombie link (gateway/DNS unreachable)");
                    return;
                }
            }
        }
        return;
    }

    if (state_ == WifiState::CONNECTED) {
        state_ = WifiState::DISCONNECTED;
        reconnectFailures_ = 0;
        healthFailures_ = 0;
        lastAttemptMs_ = millis();
        AppLog::net("Wi-Fi dropped (%s) — starting reconnect watchdog", statusReason(rawStatus));
    }

    const uint32_t now = millis();

    // If STA never connected after boot within timeout, open Setup AP for wireless recovery
    if (!hasEverConnected_ && (now - bootConnectStartMs_) >= WIFI_STA_FALLBACK_TIMEOUT_MS) {
        AppLog::net("Boot connect to '%s' timed out — opening Setup AP", creds_.ssid);
        enterSetupAp();
        return;
    }

    if ((now - lastAttemptMs_) >= WIFI_RETRY_INTERVAL_MS) {
        lastAttemptMs_ = now;
        ++reconnectFailures_;
        AppLog::net("Reconnect attempt %u/%u failed (%s)",
                    reconnectFailures_,
                    WIFI_MAX_RETRIES_BEFORE_RESET,
                    statusReason(rawStatus));

        if (hasEverConnected_ && reconnectFailures_ >= WIFI_MAX_RETRIES_BEFORE_RESET) {
            const bool ssidVisible = isTargetSsidVisible();
            char msg[96];
            snprintf(msg,
                     sizeof(msg),
                     "Wi-Fi stuck offline (%s visible=%s)",
                     creds_.ssid,
                     ssidVisible ? "yes" : "no");
            triggerSelfReset(msg);
            return;
        }

        WiFi.disconnect();
        WiFi.begin(creds_.ssid, creds_.password);
    }
}
