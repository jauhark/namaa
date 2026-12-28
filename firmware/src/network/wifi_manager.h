#pragma once

#include <Arduino.h>
#include <functional>
#include "storage/wifi_config_store.h"

enum class WifiState : uint8_t {
    UNCONFIGURED = 0,
    CONNECTING,
    CONNECTED,
    DISCONNECTED,
    SETUP_AP
};

class WifiManager {
public:
    explicit WifiManager(std::function<void()> onBeforeSelfReset = nullptr);

    void begin();
    void update();

    bool isConfigured() const;
    bool isConnected() const;
    bool isApMode() const;
    WifiState state() const;

    String currentSsid() const;
    String ipAddress() const;
    int32_t rssi() const;

    bool saveCredentialsAndReboot(const String& ssid, const String& password);
    void enterSetupAp();
    void notifyTraffic();

private:
    void startSta();
    void checkSetupButton();
    bool isTargetSsidVisible() const;
    bool isLinkHealthy() const;
    void triggerSelfReset(const char* reason);

    std::function<void()> onBeforeSelfReset_;
    WifiConfigStore store_;
    WifiCredentials creds_;
    WifiState state_ = WifiState::UNCONFIGURED;
    bool hasEverConnected_ = false;
    bool mdnsStarted_ = false;
    bool ntpStarted_ = false;
    bool rebootPending_ = false;
    uint8_t reconnectFailures_ = 0;
    uint8_t healthFailures_ = 0;
    uint32_t bootConnectStartMs_ = 0;
    uint32_t lastAttemptMs_ = 0;
    uint32_t lastHealthCheckMs_ = 0;
    uint32_t setupApEnteredMs_ = 0;
    uint32_t rebootAtMs_ = 0;
    uint32_t buttonPressStartMs_ = 0;
};
