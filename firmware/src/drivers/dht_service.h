#pragma once

#include <DHT.h>
#include <stddef.h>
#include <stdint.h>

struct DhtReading {
    float tempC = 0.0f;
    float humidityPct = 0.0f;
    bool valid = false;
    uint32_t lastReadMs = 0;
};

struct DhtSample {
    int16_t tempTenths = 0;   // Temperature * 10 (e.g. 264 -> 26.4 C)
    uint16_t humTenths = 0;   // Humidity * 10 (e.g. 635 -> 63.5 %)
    uint32_t uptimeSec = 0;   // Device uptime in seconds when sampled
};

class DhtService {
public:
    static constexpr size_t kHistoryCapacity = 60;  // 60 x 2.5 s = 2.5 min live ring buffer

    explicit DhtService(uint8_t pin, uint32_t intervalMs = 2500);

    void begin();
    void update();

    const DhtReading& reading() const;
    size_t historyCount() const;
    DhtSample historyAt(size_t index) const;

private:
    void pushSample(float tempC, float humidityPct, uint32_t nowMs);

    DHT dht_;
    uint8_t pin_;
    uint32_t intervalMs_;
    DhtReading reading_;
    DhtSample history_[kHistoryCapacity];
    size_t historyHead_ = 0;
    size_t historyCount_ = 0;
    bool hasPolled_ = false;
    bool loggedFailure_ = false;
};
