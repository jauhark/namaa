#include "relay_service.h"

#include <Arduino.h>

RelayService::RelayService(const char* name, uint8_t pin, bool activeLow)
    : name_(name), pin_(pin), activeLow_(activeLow) {}

void RelayService::begin() {
    // Pre-load OFF level BEFORE setting OUTPUT mode so relay never glitches ON at boot
    writePin(false);
    pinMode(pin_, OUTPUT);
    state_ = false;
}

void RelayService::set(bool on) {
    state_ = on;
    writePin(on);
}

bool RelayService::toggle() {
    set(!state_);
    return state_;
}

bool RelayService::isOn() const {
    return state_;
}

const char* RelayService::name() const {
    return name_;
}

uint8_t RelayService::pin() const {
    return pin_;
}

void RelayService::writePin(bool on) {
    const uint8_t level = activeLow_ ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
    digitalWrite(pin_, level);
}
