#pragma once

#include <stdint.h>

enum class LedPattern : uint8_t {
    CONNECTED_IDLE = 0,  // Slow steady heartbeat: 1000 ms ON / 1000 ms OFF (50% duty)
    COMM_ACTIVE,         // High-duty packet burst: 200 ms ON / 50 ms OFF (0.25 s, 80% duty)
    CONNECTING,          // Fast even blink: 125 ms ON / 125 ms OFF (0.25 s, 50% duty)
    DISCONNECTED,        // Short reminder pulse: 120 ms ON / 1380 ms OFF (8% duty)
    SETUP_AP,            // Double blink: 150 ms ON x2, 1200 ms pause (NAMAA-Setup AP)
    UNCONFIGURED         // Same double blink when no credentials exist
};

class LedService {
public:
    explicit LedService(uint8_t pin, bool activeLow = true);

    void begin();
    void update();

    void setPattern(LedPattern pattern);
    LedPattern pattern() const;

    // Trigger high-duty 0.25 s activity burst when packets are sent/received
    void notifyCommActivity(uint32_t holdMs = 450);

    // Direct blink tick used during blocking OTA progress callbacks
    void toggleActivity();

private:
    struct BlinkStep {
        bool on;
        uint16_t durationMs;
    };

    void writePin(bool on);
    const BlinkStep* getSequence(LedPattern pattern, uint8_t& count) const;

    uint8_t pin_;
    bool activeLow_;
    bool pinState_ = false;
    LedPattern basePattern_ = LedPattern::CONNECTED_IDLE;
    LedPattern activePattern_ = LedPattern::CONNECTED_IDLE;
    uint8_t stepIndex_ = 0;
    uint32_t stepStartMs_ = 0;
    uint32_t commActiveUntilMs_ = 0;
};
