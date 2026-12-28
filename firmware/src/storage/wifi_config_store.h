#pragma once

#include <stddef.h>
#include <stdint.h>

struct WifiCredentials {
    char ssid[33] = {0};
    char password[65] = {0};
};

class WifiConfigStore {
public:
    void begin();
    bool load(WifiCredentials& out) const;
    bool save(const char* ssid, const char* password);
    void clear();
};
