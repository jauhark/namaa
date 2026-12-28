#include "wifi_config_store.h"

#include <string.h>
#include "config.h"
#include "eeprom_store.h"

namespace {
using Store = EepromStore<WifiCredentials, EEPROM_WIFI_ADDR, 0x4E414D41UL, 1, 0x5A>;
}  // namespace

void WifiConfigStore::begin() {
    static_assert(sizeof(Store::Record) <= (EEPROM_STATE_ADDR - EEPROM_WIFI_ADDR),
                  "WifiConfigStore record overlaps StateStore EEPROM region");
    Store::begin();
}

bool WifiConfigStore::load(WifiCredentials& out) const {
    WifiCredentials tmp{};
    if (!Store::load(tmp)) {
        return false;
    }
    tmp.ssid[sizeof(tmp.ssid) - 1] = '\0';
    tmp.password[sizeof(tmp.password) - 1] = '\0';
    if (strlen(tmp.ssid) == 0) {
        return false;
    }
    out = tmp;
    return true;
}

bool WifiConfigStore::save(const char* ssid, const char* password) {
    if (ssid == nullptr || strlen(ssid) == 0) {
        return false;
    }
    WifiCredentials data{};
    strncpy(data.ssid, ssid, sizeof(data.ssid) - 1);
    if (password != nullptr) {
        strncpy(data.password, password, sizeof(data.password) - 1);
    }
    return Store::save(data);
}

void WifiConfigStore::clear() {
    Store::clear();
}
