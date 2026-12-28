#pragma once

#include <Arduino.h>
#include <EEPROM.h>
#include <stddef.h>
#include <stdint.h>
#include "config.h"

// Reusable DRY EEPROM record store with magic header, version, and XOR checksum.
template <typename Payload, int BaseAddr, uint32_t Magic, uint8_t Version, uint8_t Seed>
class EepromStore {
public:
    struct Record {
        uint32_t magic;
        uint8_t version;
        Payload data;
        uint8_t checksum;
    };

    static void begin() {
        static_assert(BaseAddr >= 0, "BaseAddr must be non-negative");
        static_assert(static_cast<size_t>(BaseAddr) + sizeof(Record) <= EEPROM_TOTAL_SIZE,
                      "EepromStore record exceeds EEPROM_TOTAL_SIZE");
        EEPROM.begin(EEPROM_TOTAL_SIZE);
    }

    static bool load(Payload& out) {
        Record rec{};
        EEPROM.get(BaseAddr, rec);
        if (rec.magic != Magic || rec.version != Version) {
            return false;
        }
        if (rec.checksum != computeChecksum(rec)) {
            return false;
        }
        out = rec.data;
        return true;
    }

    static bool save(const Payload& data) {
        Record rec{};
        rec.magic = Magic;
        rec.version = Version;
        rec.data = data;
        rec.checksum = computeChecksum(rec);
        EEPROM.put(BaseAddr, rec);
        return EEPROM.commit();
    }

    static void clear() {
        Record empty{};
        EEPROM.put(BaseAddr, empty);
        EEPROM.commit();
    }

private:
    static uint8_t computeChecksum(const Record& rec) {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&rec);
        const size_t len = offsetof(Record, checksum);
        uint8_t acc = Seed;
        for (size_t i = 0; i < len; ++i) {
            acc ^= bytes[i];
        }
        return acc;
    }
};
