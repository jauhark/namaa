# NAMAA Firmware & Filesystem Changelog

Tracks every `FIRMWARE_VERSION` and `FILESYSTEM_VERSION` change (defined in `include/version.h`).

| Date | Firmware | Filesystem | Summary |
|---|---|---|---|
| 2026-12-29 | `1.2.5` | `1.2.3` | Performance overhaul: removed blocking TCP gateway probe (now skips health probe during active HTTP traffic + uses fast UDP DNS when idle), cached `LittleFS.info()` for 30 s, removed 3 JPEG image requests, stripped `backdrop-filter` blur & halved CSS size, added in-flight fetch guard, and stopped 2.5 s `/api/logs` polling spam. |
| 2026-12-29 | `1.2.4` | `1.2.2` | Added automatic NTP time sync on Wi-Fi connect and persisted UTC epoch timestamps (`ts`) in `/logs.jsonl` (rendered as local `DD MMM HH:MM:SS` in the Logs tab, with `+Xs` uptime fallback before sync). |
| 2026-12-29 | `1.2.3` | `1.2.1` | Hardened Wi-Fi reliability: disabled ESP8266 modem sleep (`WIFI_NONE_SLEEP`), added active 60 s gateway/DNS zombie-link watchdog (auto-resets after 3 consecutive failures), and added 5 min auto-retry from idle `NAMAA-Setup` AP back to STA. |
| 2026-12-29 | `1.2.2` | `1.2.1` | Safety lock: 230 V AC water pump relay (`D6`) is now guaranteed OFF on every boot, reset, self-reset, and OTA firmware update (never persisted ON in EEPROM). |
| 2026-12-29 | `1.2.1` | `1.2.1` | Converted UI into a clean Zentara-styled ESP-12E dev panel: removed product photos & intro/marketing copy, added dedicated temperature/humidity visual (`/img/climate-visual.jpg`), and added automatic cleanup of obsolete GitHub Actions runs in `release.yml`. |
| 2026-12-28 | `1.2.0` | `1.2.0` | Full-fledged website UI revamp inspired by Zentara: full-width editorial layout, floating cobalt 3D hero banner with frosted-glass navbar & live climate card, bespoke WebP artwork served from `/img/`, numbered actuator cards, and full-width ESP-12E memory & Cloud OTA sections. |
| 2026-12-28 | `1.1.0` | `1.1.0` | Added GitHub Releases Pull-Based HTTPS Cloud OTA (`jauhark/namaa`), moved OTA/AP passwords into `secrets.h`, added live ESP-12E memory/flash/LittleFS telemetry (`/api/status` `memory`), and restyled the web panel with the Cobalt Blue & Crisp White theme. |
| 2026-12-28 | `1.0.0` | `1.0.0` | Initial modular architecture (`drivers/`, `network/`, `storage/`): DHT22 + Zoom Fit time graph, Grow Light 1 kHz PWM (`D1`), Cooling Fan 30–100 Hz PWM / Direct DC (`D2`), Water Pump Active-LOW Relay (`D6`), local ArduinoOTA, EEPROM Wi-Fi + state resume, and 500-entry LittleFS persistent logs. |
