#pragma once

#include <stdint.h>

struct PersistedState {
    uint8_t growLedPct = 0;
    uint8_t fanPct = 0;
    uint16_t fanFreqHz = 50;
    bool fanPwmEnabled = true;
    bool pumpOn = false;
    uint16_t selfResetCount = 0;
};

class StateStore {
public:
    void begin();
    bool load(PersistedState& out) const;
    bool save(const PersistedState& state);
    void clear();
};
