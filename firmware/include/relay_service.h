#pragma once

#include <stdint.h>

class RelayService {
public:
    RelayService(const char* name, uint8_t pin, bool activeLow = true);

    // Safe boot init: pre-loads OFF state before switching pin to OUTPUT.
    void begin();
    void set(bool on);
    bool toggle();

    bool isOn() const;
    const char* name() const;
    uint8_t pin() const;

private:
    void writePin(bool on);

    const char* name_;
    uint8_t pin_;
    bool activeLow_;
    bool state_ = false;
};

