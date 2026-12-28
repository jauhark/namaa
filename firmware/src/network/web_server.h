#pragma once

#include <ESP8266WebServer.h>
#include <functional>
#include "config.h"
#include "drivers/dht_service.h"
#include "drivers/pwm_output_service.h"
#include "drivers/relay_service.h"
#include "network/cloud_ota_service.h"
#include "network/ota_service.h"
#include "network/wifi_manager.h"

class WebServer {
public:
    WebServer(PwmOutputService& growLed,
              PwmOutputService& fanPwm,
              RelayService& pumpRelay,
              WifiManager& wifi,
              const DhtService& dht,
              const OtaService& ota,
              CloudOtaService& cloudOta,
              bool fsReady,
              uint16_t selfResetCount = 0,
              std::function<void()> onCommActivity = nullptr);

    void begin();
    void update();

private:
    void handleRoot();
    void handleStatus();
    void handlePins();
    void handleDhtHistory();
    void handleGrowLed();
    void handleFan();
    void handleRelay();
    void handleWifiScan();
    void handleWifiSave();
    void handleOtaCheck();
    void handleOtaInstall();
    void handleLogs();
    void handleLogsClear();
    void handleNotFound();
    void notifyActivity();

    PwmOutputService& growLed_;
    PwmOutputService& fanPwm_;
    RelayService& pumpRelay_;
    WifiManager& wifi_;
    const DhtService& dht_;
    const OtaService& ota_;
    CloudOtaService& cloudOta_;
    bool fsReady_ = false;
    uint16_t selfResetCount_ = 0;
    size_t cachedFsUsed_ = 0;
    size_t cachedFsTotal_ = 0;
    uint32_t lastFsInfoMs_ = 0;
    std::function<void()> onCommActivity_;
    ESP8266WebServer server_{HTTP_PORT};
};
