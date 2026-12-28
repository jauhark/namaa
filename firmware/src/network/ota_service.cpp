#include "ota_service.h"

#include <Arduino.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include "config.h"

OtaService::OtaService(std::function<void()> onBeforeUpdate,
                       std::function<void()> onActivityTick)
    : onBeforeUpdate_(onBeforeUpdate), onActivityTick_(onActivityTick) {}

void OtaService::begin() {
    if (started_) {
        return;
    }

    ArduinoOTA.setHostname(MDNS_HOSTNAME);
    if (strlen(OTA_PASSWORD) > 0) {
        ArduinoOTA.setPassword(OTA_PASSWORD);
    }

    ArduinoOTA.onStart([this]() {
        const bool isFs = (ArduinoOTA.getCommand() == U_FS);
        Serial.printf("\n[OTA] Update starting (%s)...\n", isFs ? "LittleFS" : "Firmware");

        // Force all outputs OFF before writing Flash
        if (onBeforeUpdate_) {
            onBeforeUpdate_();
        }
        if (isFs) {
            LittleFS.end();
        }
    });

    ArduinoOTA.onEnd([]() {
        Serial.println(F("\n[OTA] Update complete. Rebooting..."));
    });

    ArduinoOTA.onProgress([this](unsigned int progress, unsigned int total) {
        if (onActivityTick_) {
            onActivityTick_();
        }
        static uint8_t lastBucket = 255;
        const uint8_t pct = (total > 0) ? static_cast<uint8_t>((progress * 100U) / total) : 0;
        const uint8_t bucket = pct / 20U;
        if (bucket != lastBucket) {
            lastBucket = bucket;
            Serial.printf("[OTA] Progress: %u%%\n", pct);
        }
    });

    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("[OTA] Error[%u]: ", static_cast<unsigned>(error));
        if (error == OTA_AUTH_ERROR) Serial.println(F("Auth Failed"));
        else if (error == OTA_BEGIN_ERROR) Serial.println(F("Begin Failed"));
        else if (error == OTA_CONNECT_ERROR) Serial.println(F("Connect Failed"));
        else if (error == OTA_RECEIVE_ERROR) Serial.println(F("Receive Failed"));
        else if (error == OTA_END_ERROR) Serial.println(F("End Failed"));
    });

    ArduinoOTA.begin(false);  // WifiManager already manages mDNS
    started_ = true;
    Serial.printf("[OTA] Ready (hostname: %s.local)\n", MDNS_HOSTNAME);
}

void OtaService::update(bool networkReady) {
    if (!networkReady) {
        return;
    }
    if (!started_) {
        begin();
    }
    ArduinoOTA.handle();
}

bool OtaService::isReady() const {
    return started_;
}
