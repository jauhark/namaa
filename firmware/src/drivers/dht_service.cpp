#include "dht_service.h"

#include <Arduino.h>
#include <math.h>
#include "storage/log_service.h"

DhtService::DhtService(uint8_t pin, uint32_t intervalMs)
    : dht_(pin, DHT22), pin_(pin), intervalMs_(intervalMs) {}

void DhtService::begin() {
    dht_.begin();
    reading_ = DhtReading{};
    historyHead_ = 0;
    historyCount_ = 0;
    hasPolled_ = false;
    loggedFailure_ = false;
    Serial.printf("[DHT22] Initialized on GPIO%u (poll every %lu ms, %u-sample history)\n",
                  pin_,
                  static_cast<unsigned long>(intervalMs_),
                  static_cast<unsigned>(kHistoryCapacity));
}

void DhtService::update() {
    const uint32_t now = millis();
    if (hasPolled_ && (now - reading_.lastReadMs) < intervalMs_) {
        return;
    }

    hasPolled_ = true;
    reading_.lastReadMs = now;

    const float humidity = dht_.readHumidity();
    const float tempC = dht_.readTemperature();

    if (isnan(humidity) || isnan(tempC)) {
        reading_.valid = false;
        if (!loggedFailure_) {
            loggedFailure_ = true;
            AppLog::sensor("DHT22 read failed on GPIO%u (check wiring & 3V3)", pin_);
        }
        return;
    }

    const bool wasInvalid = !reading_.valid;
    reading_.tempC = tempC;
    reading_.humidityPct = humidity;
    reading_.valid = true;
    pushSample(tempC, humidity, now);

    if (wasInvalid || loggedFailure_) {
        loggedFailure_ = false;
        AppLog::sensor("DHT22 online: %.1f C, %.1f%% RH", tempC, humidity);
    }
}

void DhtService::pushSample(float tempC, float humidityPct, uint32_t nowMs) {
    DhtSample s;
    s.tempTenths = static_cast<int16_t>(roundf(tempC * 10.0f));
    const float clampedHum = constrain(humidityPct, 0.0f, 100.0f);
    s.humTenths = static_cast<uint16_t>(roundf(clampedHum * 10.0f));
    s.uptimeSec = nowMs / 1000UL;

    history_[historyHead_] = s;
    historyHead_ = (historyHead_ + 1U) % kHistoryCapacity;
    if (historyCount_ < kHistoryCapacity) {
        ++historyCount_;
    }
}

const DhtReading& DhtService::reading() const {
    return reading_;
}

size_t DhtService::historyCount() const {
    return historyCount_;
}

DhtSample DhtService::historyAt(size_t index) const {
    if (index >= historyCount_) {
        return DhtSample{};
    }
    const size_t start = (historyCount_ < kHistoryCapacity) ? 0U : historyHead_;
    return history_[(start + index) % kHistoryCapacity];
}
