#include "led_service.h"

#include <Arduino.h>

namespace {
constexpr uint8_t kTwoStep = 2;
constexpr uint8_t kFourStep = 4;
}  // namespace

LedService::LedService(uint8_t pin, bool activeLow)
    : pin_(pin), activeLow_(activeLow) {}

void LedService::begin() {
    writePin(false);
    pinMode(pin_, OUTPUT);
    basePattern_ = LedPattern::CONNECTED_IDLE;
    activePattern_ = LedPattern::CONNECTED_IDLE;
    stepIndex_ = 0;
    stepStartMs_ = millis();
    commActiveUntilMs_ = 0;
}

const LedService::BlinkStep* LedService::getSequence(LedPattern pattern, uint8_t& count) const {
    static const BlinkStep kConnectedIdle[kTwoStep] = {
        {true, 1000},
        {false, 1000}
    };
    static const BlinkStep kCommActive[kTwoStep] = {
        {true, 200},
        {false, 50}
    };
    static const BlinkStep kConnecting[kTwoStep] = {
        {true, 125},
        {false, 125}
    };
    static const BlinkStep kDisconnected[kTwoStep] = {
        {true, 120},
        {false, 1380}
    };
    static const BlinkStep kDoubleBlink[kFourStep] = {
        {true, 150},
        {false, 150},
        {true, 150},
        {false, 1200}
    };

    switch (pattern) {
        case LedPattern::CONNECTED_IDLE:
            count = kTwoStep;
            return kConnectedIdle;
        case LedPattern::COMM_ACTIVE:
            count = kTwoStep;
            return kCommActive;
        case LedPattern::CONNECTING:
            count = kTwoStep;
            return kConnecting;
        case LedPattern::DISCONNECTED:
            count = kTwoStep;
            return kDisconnected;
        case LedPattern::SETUP_AP:
        case LedPattern::UNCONFIGURED:
        default:
            count = kFourStep;
            return kDoubleBlink;
    }
}

void LedService::setPattern(LedPattern pattern) {
    basePattern_ = pattern;
}

LedPattern LedService::pattern() const {
    return activePattern_;
}

void LedService::notifyCommActivity(uint32_t holdMs) {
    commActiveUntilMs_ = millis() + holdMs;
}

void LedService::update() {
    const uint32_t now = millis();
    const bool commBusy =
        (basePattern_ == LedPattern::CONNECTED_IDLE) &&
        (commActiveUntilMs_ != 0) &&
        (static_cast<int32_t>(commActiveUntilMs_ - now) > 0);

    const LedPattern desired = commBusy ? LedPattern::COMM_ACTIVE : basePattern_;

    uint8_t count = 0;
    const BlinkStep* seq = getSequence(desired, count);
    if (seq == nullptr || count == 0) {
        return;
    }

    if (desired != activePattern_) {
        activePattern_ = desired;
        stepIndex_ = 0;
        stepStartMs_ = now;
        writePin(seq[0].on);
        return;
    }

    if ((now - stepStartMs_) >= seq[stepIndex_].durationMs) {
        stepStartMs_ = now;
        stepIndex_ = static_cast<uint8_t>((stepIndex_ + 1U) % count);
        writePin(seq[stepIndex_].on);
    }
}

void LedService::toggleActivity() {
    writePin(!pinState_);
}

void LedService::writePin(bool on) {
    pinState_ = on;
    const uint8_t level = activeLow_ ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
    digitalWrite(pin_, level);
}
