#pragma once

#include <stdint.h>

// Independent per-pin hardware-timer PWM driver (uses ESP8266 startWaveform so
// Grow Light @ 1 kHz and 2-wire Brushless Fan @ 30-100 Hz never interfere).
// Supports optional direct digital ON/OFF mode (pwmEnabled = false, zero chopping).
class PwmOutputService {
public:
    PwmOutputService(uint8_t pin,
                     uint32_t defaultFreqHz,
                     uint32_t minFreqHz,
                     uint32_t maxFreqHz,
                     const char* label = "PWM");

    void begin();
    void setPercent(uint8_t pct);
    void setFrequencyHz(uint32_t freqHz);
    void setPwmEnabled(bool enabled);

    uint8_t percent() const;
    uint32_t frequencyHz() const;
    uint32_t minFrequencyHz() const;
    uint32_t maxFrequencyHz() const;
    bool isPwmEnabled() const;
    bool isOn() const;

private:
    void applyOutput();

    uint8_t pin_;
    uint32_t freqHz_;
    uint32_t minFreqHz_;
    uint32_t maxFreqHz_;
    const char* label_;
    uint8_t percent_ = 0;
    bool pwmEnabled_ = true;
};
