#pragma once

#include <Arduino.h>
#include <functional>
#include <stdint.h>

enum class CloudOtaState : uint8_t {
    IDLE,
    CHECKING,
    UP_TO_DATE,
    UPDATE_AVAILABLE,
    UPDATING,
    ERROR
};

struct CloudOtaStatus {
    CloudOtaState state = CloudOtaState::IDLE;
    String latestFwVersion;
    String latestFsVersion;
    String lastError;
    uint32_t lastCheckSec = 0;
    bool updateAvailable = false;
};

class CloudOtaService {
public:
    explicit CloudOtaService(std::function<void()> onBeforeUpdate = nullptr,
                             std::function<void()> onActivityTick = nullptr);

    void update(bool networkReady);
    void requestCheck(bool autoInstall = false);
    void requestInstall();

    const CloudOtaStatus& status() const;
    const char* stateName() const;

private:
    bool checkManifest();
    void performUpdate();

    std::function<void()> onBeforeUpdate_;
    std::function<void()> onActivityTick_;
    CloudOtaStatus status_{};

    String pendingFwUrl_;
    String pendingFsUrl_;

    uint32_t wifiConnectedAtMs_ = 0;
    uint32_t lastPollMs_ = 0;
    bool initialCheckDone_ = false;
    bool checkRequested_ = false;
    bool installRequested_ = false;
    bool autoInstallOnCheck_ = false;
};
