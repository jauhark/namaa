#include "pwm_output_service.h"

#include <Arduino.h>
#include <core_esp8266_waveform.h>

PwmOutputService::PwmOutputService(uint8_t pin,
                                   uint32_t defaultFreqHz,
                                   uint32_t minFreqHz,
                                   uint32_t maxFreqHz,
                                   const char* label)
    : pin_(pin),
      freqHz_(defaultFreqHz),
      minFreqHz_(minFreqHz),
      maxFreqHz_(maxFreqHz),
      label_(label) {}

void PwmOutputService::begin() {
    stopWaveform(pin_);
    digitalWrite(pin_, LOW);
    pinMode(pin_, OUTPUT);
    percent_ = 0;
    pwmEnabled_ = true;
    Serial.printf("[PWM:%s] Initialized on GPIO%u (%lu Hz, range %lu..%lu Hz)\n",
                  label_,
                  pin_,
                  static_cast<unsigned long>(freqHz_),
                  static_cast<unsigned long>(minFreqHz_),
                  static_cast<unsigned long>(maxFreqHz_));
}

void PwmOutputService::setPercent(uint8_t pct) {
    if (pct > 100) {
        pct = 100;
    }
    percent_ = pct;
    applyOutput();
}

void PwmOutputService::setFrequencyHz(uint32_t freqHz) {
    if (freqHz < minFreqHz_) {
        freqHz = minFreqHz_;
    } else if (freqHz > maxFreqHz_) {
        freqHz = maxFreqHz_;
    }
    freqHz_ = freqHz;
    if (pwmEnabled_ && percent_ > 0 && percent_ < 100) {
        applyOutput();
    }
}

void PwmOutputService::setPwmEnabled(bool enabled) {
    if (pwmEnabled_ == enabled) {
        return;
    }
    pwmEnabled_ = enabled;
    if (!pwmEnabled_ && percent_ > 0) {
        percent_ = 100;
    }
    applyOutput();
}

void PwmOutputService::applyOutput() {
    if (percent_ == 0) {
        stopWaveform(pin_);
        digitalWrite(pin_, LOW);
        return;
    }
    if (!pwmEnabled_ || percent_ >= 100) {
        stopWaveform(pin_);
        digitalWrite(pin_, HIGH);
        return;
    }

    const uint32_t periodUs = 1000000UL / freqHz_;
    uint32_t highUs = (periodUs * percent_) / 100UL;
    constexpr uint32_t kMinEdgeUs = 10UL;
    if (highUs < kMinEdgeUs) {
        highUs = kMinEdgeUs;
    } else if (highUs > periodUs - kMinEdgeUs) {
        highUs = periodUs - kMinEdgeUs;
    }
    const uint32_t lowUs = periodUs - highUs;
    startWaveform(pin_, highUs, lowUs, 0);
}

uint8_t PwmOutputService::percent() const {
    return percent_;
}

uint32_t PwmOutputService::frequencyHz() const {
    return freqHz_;
}

uint32_t PwmOutputService::minFrequencyHz() const {
    return minFreqHz_;
}

uint32_t PwmOutputService::maxFrequencyHz() const {
    return maxFreqHz_;
}

bool PwmOutputService::isPwmEnabled() const {
    return pwmEnabled_;
}

bool PwmOutputService::isOn() const {
    return percent_ > 0;
}
