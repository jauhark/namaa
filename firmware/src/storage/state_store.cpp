#include "state_store.h"

#include "config.h"
#include "eeprom_store.h"

namespace {
struct PackedState {
    uint8_t growLedPct;
    uint8_t fanPct;
    uint16_t fanFreqHz;
    uint8_t flags;           // bit0 = fanPwmEnabled, bit1 = pumpOn
    uint16_t selfResetCount;
};

using Store = EepromStore<PackedState, EEPROM_STATE_ADDR, 0x53544154UL, 1, 0xA5>;
}  // namespace

void StateStore::begin() {
    Store::begin();
}

bool StateStore::load(PersistedState& out) const {
    PackedState raw{};
    if (!Store::load(raw)) {
        return false;
    }
    out.growLedPct = (raw.growLedPct <= 100) ? raw.growLedPct : 0;
    out.fanPct = (raw.fanPct <= 100) ? raw.fanPct : 0;
    out.fanFreqHz = raw.fanFreqHz;
    out.fanPwmEnabled = (raw.flags & 0x01U) != 0;
    out.pumpOn = (raw.flags & 0x02U) != 0;
    out.selfResetCount = raw.selfResetCount;
    return true;
}

bool StateStore::save(const PersistedState& state) {
    PackedState raw{};
    raw.growLedPct = (state.growLedPct <= 100) ? state.growLedPct : 100;
    raw.fanPct = (state.fanPct <= 100) ? state.fanPct : 100;
    raw.fanFreqHz = state.fanFreqHz;
    raw.flags = (state.fanPwmEnabled ? 0x01U : 0x00U) | (state.pumpOn ? 0x02U : 0x00U);
    raw.selfResetCount = state.selfResetCount;
    return Store::save(raw);
}

void StateStore::clear() {
    Store::clear();
}
