#include "cloud_ota_service.h"

#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <ESP8266httpUpdate.h>
#include <LittleFS.h>
#include <WiFiClientSecureBearSSL.h>

#include "config.h"
#include "storage/log_service.h"

namespace {
// GitHub CDN sends full 16 KB TLS records without MFLN; keep RX at 16384 and TX tiny (512)
constexpr uint16_t kTlsRxBufSize = 16384;
constexpr uint16_t kTlsTxBufSize = 512;

bool parseSemver(const String& ver, uint16_t& major, uint16_t& minor, uint16_t& patch) {
    String s = ver;
    s.trim();
    if (s.startsWith("v") || s.startsWith("V")) {
        s = s.substring(1);
    }
    const int dot1 = s.indexOf('.');
    if (dot1 < 0) {
        return false;
    }
    const int dot2 = s.indexOf('.', dot1 + 1);
    major = static_cast<uint16_t>(s.substring(0, dot1).toInt());
    if (dot2 < 0) {
        minor = static_cast<uint16_t>(s.substring(dot1 + 1).toInt());
        patch = 0;
    } else {
        minor = static_cast<uint16_t>(s.substring(dot1 + 1, dot2).toInt());
        patch = static_cast<uint16_t>(s.substring(dot2 + 1).toInt());
    }
    return true;
}

bool isNewerVersion(const String& remote, const char* current) {
    uint16_t rMaj = 0, rMin = 0, rPat = 0;
    uint16_t cMaj = 0, cMin = 0, cPat = 0;
    if (!parseSemver(remote, rMaj, rMin, rPat) ||
        !parseSemver(String(current), cMaj, cMin, cPat)) {
        return false;
    }
    if (rMaj != cMaj) return rMaj > cMaj;
    if (rMin != cMin) return rMin > cMin;
    return rPat > cPat;
}

String extractJsonString(const String& body, const char* key) {
    String needle = "\"";
    needle += key;
    needle += "\"";
    int pos = body.indexOf(needle);
    if (pos < 0) {
        return String();
    }
    pos = body.indexOf(':', pos + needle.length());
    if (pos < 0) {
        return String();
    }
    const int openQuote = body.indexOf('"', pos + 1);
    if (openQuote < 0) {
        return String();
    }
    const int closeQuote = body.indexOf('"', openQuote + 1);
    if (closeQuote < 0) {
        return String();
    }
    String val = body.substring(openQuote + 1, closeQuote);
    val.trim();
    return val;
}

bool isAllowedGithubUrl(const String& url) {
    return url.startsWith("https://github.com/") ||
           url.startsWith("https://objects.githubusercontent.com/") ||
           url.startsWith("https://release-assets.githubusercontent.com/");
}
}  // namespace

CloudOtaService::CloudOtaService(std::function<void()> onBeforeUpdate,
                                 std::function<void()> onActivityTick)
    : onBeforeUpdate_(onBeforeUpdate), onActivityTick_(onActivityTick) {}

void CloudOtaService::requestCheck(bool autoInstall) {
    checkRequested_ = true;
    autoInstallOnCheck_ = autoInstall;
}

void CloudOtaService::requestInstall() {
    installRequested_ = true;
}

const CloudOtaStatus& CloudOtaService::status() const {
    return status_;
}

const char* CloudOtaService::stateName() const {
    switch (status_.state) {
        case CloudOtaState::IDLE:             return "idle";
        case CloudOtaState::CHECKING:         return "checking";
        case CloudOtaState::UP_TO_DATE:       return "up_to_date";
        case CloudOtaState::UPDATE_AVAILABLE: return "update_available";
        case CloudOtaState::UPDATING:         return "updating";
        case CloudOtaState::ERROR:
        default:                              return "error";
    }
}

void CloudOtaService::update(bool networkReady) {
    if (!networkReady) {
        wifiConnectedAtMs_ = 0;
        return;
    }

    const uint32_t now = millis();
    if (wifiConnectedAtMs_ == 0) {
        wifiConnectedAtMs_ = now;
    }

    // Scheduled background checks auto-install when a newer release is published
    if (!initialCheckDone_ && (now - wifiConnectedAtMs_ >= CLOUD_OTA_BOOT_DELAY_MS)) {
        initialCheckDone_ = true;
        lastPollMs_ = now;
        checkRequested_ = true;
        autoInstallOnCheck_ = true;
    } else if (initialCheckDone_ && (now - lastPollMs_ >= CLOUD_OTA_POLL_INTERVAL_MS)) {
        lastPollMs_ = now;
        checkRequested_ = true;
        autoInstallOnCheck_ = true;
    }

    if (checkRequested_) {
        const bool shouldInstall = autoInstallOnCheck_;
        checkRequested_ = false;
        autoInstallOnCheck_ = false;
        if (checkManifest() && status_.updateAvailable && shouldInstall) {
            installRequested_ = true;
        }
    }

    if (installRequested_) {
        installRequested_ = false;
        if (!status_.updateAvailable || pendingFwUrl_.length() == 0) {
            // Re-check manifest first if user clicked Install directly
            if (!checkManifest() || !status_.updateAvailable) {
                return;
            }
        }
        performUpdate();
    }
}

bool CloudOtaService::checkManifest() {
    status_.state = CloudOtaState::CHECKING;
    status_.lastError = "";
    status_.lastCheckSec = millis() / 1000UL;

    if (onActivityTick_) {
        onActivityTick_();
    }

    AppLog::net("Cloud OTA: checking %s", GITHUB_OTA_REPO);

    BearSSL::WiFiClientSecure client;
    client.setInsecure();
    client.setBufferSizes(kTlsRxBufSize, kTlsTxBufSize);

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setRedirectLimit(5);
    http.setTimeout(10000);
    http.setUserAgent(F("NAMAA-ESP8266-OTA"));

    if (!http.begin(client, CLOUD_OTA_MANIFEST_URL)) {
        status_.state = CloudOtaState::ERROR;
        status_.lastError = F("HTTPS begin failed");
        AppLog::error("Cloud OTA: HTTPS begin failed");
        return false;
    }

    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        status_.state = CloudOtaState::ERROR;
        if (code == HTTP_CODE_NOT_FOUND) {
            status_.lastError = F("No GitHub release yet (404)");
            AppLog::net("Cloud OTA: no release manifest yet (HTTP 404)");
        } else if (code > 0) {
            status_.lastError = String(F("HTTP ")) + String(code);
            AppLog::error("Cloud OTA: manifest HTTP %d", code);
        } else {
            status_.lastError = http.errorToString(code);
            AppLog::error("Cloud OTA: %s", status_.lastError.c_str());
        }
        http.end();
        return false;
    }

    const String payload = http.getString();
    http.end();

    const String fwVer = extractJsonString(payload, "fw_version");
    const String fwUrl = extractJsonString(payload, "fw_url");
    const String fsVer = extractJsonString(payload, "fs_version");
    const String fsUrl = extractJsonString(payload, "fs_url");

    if (fwVer.length() == 0 || !isAllowedGithubUrl(fwUrl)) {
        status_.state = CloudOtaState::ERROR;
        status_.lastError = F("Invalid manifest.json");
        AppLog::error("Cloud OTA: invalid manifest.json");
        return false;
    }

    status_.latestFwVersion = fwVer;
    status_.latestFsVersion = fsVer;
    pendingFwUrl_ = fwUrl;
    pendingFsUrl_ = isAllowedGithubUrl(fsUrl) ? fsUrl : String();

    if (isNewerVersion(fwVer, FIRMWARE_VERSION)) {
        status_.updateAvailable = true;
        status_.state = CloudOtaState::UPDATE_AVAILABLE;
        AppLog::net("Cloud OTA: update available v%s -> v%s", FIRMWARE_VERSION, fwVer.c_str());
    } else {
        status_.updateAvailable = false;
        status_.state = CloudOtaState::UP_TO_DATE;
        AppLog::net("Cloud OTA: up to date (v%s)", FIRMWARE_VERSION);
    }

    return true;
}

void CloudOtaService::performUpdate() {
    if (pendingFwUrl_.length() == 0 || !isAllowedGithubUrl(pendingFwUrl_)) {
        status_.state = CloudOtaState::ERROR;
        status_.lastError = F("Invalid firmware URL");
        return;
    }

    status_.state = CloudOtaState::UPDATING;
    status_.lastError = "";

    // Save EEPROM state & force all loads OFF before touching Flash
    if (onBeforeUpdate_) {
        onBeforeUpdate_();
    }

    BearSSL::WiFiClientSecure client;
    client.setInsecure();
    client.setBufferSizes(kTlsRxBufSize, kTlsTxBufSize);
    client.setTimeout(15000);

    ESPhttpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    ESPhttpUpdate.rebootOnUpdate(false);
    ESPhttpUpdate.onProgress([this](int cur, int total) {
        (void)cur;
        (void)total;
        if (onActivityTick_) {
            onActivityTick_();
        }
    });

    // Optional LittleFS update first (only when fs_version bumped & URL provided)
    if (pendingFsUrl_.length() > 0 &&
        isNewerVersion(status_.latestFsVersion, FILESYSTEM_VERSION)) {
        AppLog::reset("Cloud OTA: flashing LittleFS v%s...", status_.latestFsVersion.c_str());
        LittleFS.end();
        const t_httpUpdate_return fsRes = ESPhttpUpdate.updateFS(client, pendingFsUrl_);
        if (fsRes != HTTP_UPDATE_OK) {
            LittleFS.begin();
            status_.state = CloudOtaState::ERROR;
            status_.lastError = String(F("FS update failed: ")) + ESPhttpUpdate.getLastErrorString();
            AppLog::error("Cloud OTA FS failed: %s", ESPhttpUpdate.getLastErrorString().c_str());
            return;
        }
        LittleFS.begin();
    }

    AppLog::reset("Cloud OTA: flashing firmware v%s...", status_.latestFwVersion.c_str());
    const t_httpUpdate_return fwRes = ESPhttpUpdate.update(client, pendingFwUrl_);
    if (fwRes == HTTP_UPDATE_OK) {
        AppLog::reset("Cloud OTA: v%s installed — rebooting", status_.latestFwVersion.c_str());
        delay(250);
        ESP.restart();
    } else {
        status_.state = CloudOtaState::ERROR;
        status_.lastError = String(F("FW update failed: ")) + ESPhttpUpdate.getLastErrorString();
        AppLog::error("Cloud OTA FW failed: %s", ESPhttpUpdate.getLastErrorString().c_str());
    }
}
