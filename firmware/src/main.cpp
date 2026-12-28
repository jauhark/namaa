#include <Arduino.h>
#include <LittleFS.h>

#include "config.h"
#include "pins.h"
#include "drivers/dht_service.h"
#include "drivers/led_service.h"
#include "drivers/pwm_output_service.h"
#include "drivers/relay_service.h"
#include "storage/log_service.h"
#include "storage/state_store.h"
#include "network/cloud_ota_service.h"
#include "network/ota_service.h"
#include "network/web_server.h"
#include "network/wifi_manager.h"

namespace {
StateStore       gStateStore;
PersistedState   gSavedState;
LedService       gStatusLed(PIN_ONBOARD_LED, true);
PwmOutputService gGrowLed(PIN_LED_PWM, LED_PWM_FREQ_HZ, LED_PWM_FREQ_HZ, LED_PWM_FREQ_HZ, "GrowLED");
PwmOutputService gFanPwm(PIN_FAN_PWM, FAN_PWM_DEFAULT_FREQ_HZ, FAN_PWM_MIN_FREQ_HZ, FAN_PWM_MAX_FREQ_HZ, "Fan");
RelayService     gPumpRelay("Pump", PIN_PUMP_RELAY, true);
DhtService       gDht(PIN_DHT22, DHT_READ_INTERVAL_MS);

void saveCurrentState(bool incrementResetCounter) {
    PersistedState snap{};
    snap.growLedPct = gGrowLed.percent();
    snap.fanPct = gFanPwm.percent();
    snap.fanFreqHz = static_cast<uint16_t>(gFanPwm.frequencyHz());
    snap.fanPwmEnabled = gFanPwm.isPwmEnabled();
    snap.pumpOn = false;  // Safety: never persist pump ON across resets or OTA
    snap.selfResetCount = incrementResetCounter
                              ? static_cast<uint16_t>(gSavedState.selfResetCount + 1U)
                              : gSavedState.selfResetCount;
    gStateStore.save(snap);
}

WifiManager gWifi([]() {
    saveCurrentState(true);
});

void prepareSafeForOta() {
    AppLog::reset("OTA update starting — saving state & shutting loads OFF");
    saveCurrentState(false);
    gPumpRelay.set(false);
    gGrowLed.setPercent(0);
    gFanPwm.setPercent(0);
}

OtaService gOta(
    prepareSafeForOta,
    []() {
        gStatusLed.toggleActivity();
    });

CloudOtaService gCloudOta(
    prepareSafeForOta,
    []() {
        gStatusLed.toggleActivity();
    });

WebServer* gServer = nullptr;

LedPattern ledPatternForWifi(WifiState state) {
    switch (state) {
        case WifiState::CONNECTED:    return LedPattern::CONNECTED_IDLE;
        case WifiState::CONNECTING:   return LedPattern::CONNECTING;
        case WifiState::DISCONNECTED: return LedPattern::DISCONNECTED;
        case WifiState::SETUP_AP:     return LedPattern::SETUP_AP;
        case WifiState::UNCONFIGURED:
        default:                      return LedPattern::UNCONFIGURED;
    }
}
}  // namespace

void setup() {
    // Initialize outputs safely OFF first so relays never chatter on power-up
    gPumpRelay.begin();
    gStatusLed.begin();
    gGrowLed.begin();
    gFanPwm.begin();

    Serial.begin(SERIAL_BAUD);
    delay(200);

    // Mount LittleFS FIRST so boot/reset logs persist across restarts
    const bool fsReady = LittleFS.begin();
    AppLog::begin(fsReady);

    const String reason = ESP.getResetReason();
    const bool isPowerOn = (reason.indexOf("Power") >= 0 || reason.indexOf("External") >= 0);
    if (isPowerOn) {
        AppLog::boot("Power on (%s)", reason.c_str());
    } else {
        AppLog::reset("System reset (%s)", reason.c_str());
    }

    gStateStore.begin();
    if (gStateStore.load(gSavedState)) {
        gGrowLed.setPercent(gSavedState.growLedPct);
        gFanPwm.setFrequencyHz(gSavedState.fanFreqHz);
        gFanPwm.setPwmEnabled(gSavedState.fanPwmEnabled);
        gFanPwm.setPercent(gSavedState.fanPct);
        gPumpRelay.set(false);  // Safety: water pump is always OFF on reset/boot
        AppLog::boot("Resumed state: LED=%u%%, Fan=%u%% (%s %uHz), Pump=OFF (safety lock, auto-resets=%u)",
                     gGrowLed.percent(),
                     gFanPwm.percent(),
                     gFanPwm.isPwmEnabled() ? "PWM" : "Direct",
                     static_cast<unsigned>(gFanPwm.frequencyHz()),
                     static_cast<unsigned>(gSavedState.selfResetCount));
    } else {
        AppLog::boot("Fresh start — all loads initialized OFF");
    }

    gDht.begin();
    gWifi.begin();
    gStatusLed.setPattern(ledPatternForWifi(gWifi.state()));

    static WebServer serverInstance(
        gGrowLed,
        gFanPwm,
        gPumpRelay,
        gWifi,
        gDht,
        gOta,
        gCloudOta,
        fsReady,
        gSavedState.selfResetCount,
        []() {
            gStatusLed.notifyCommActivity();
            gWifi.notifyTraffic();
        });
    gServer = &serverInstance;
    gServer->begin();
}

void loop() {
    gDht.update();
    gWifi.update();
    gOta.update(gWifi.isConnected());
    gCloudOta.update(gWifi.isConnected());
    gStatusLed.setPattern(ledPatternForWifi(gWifi.state()));
    gStatusLed.update();
    if (gServer != nullptr) {
        gServer->update();
    }
}
