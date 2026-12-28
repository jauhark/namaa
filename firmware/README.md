# NAMAA Firmware (`ESP-12E` NodeMCU V3 / PlatformIO)

Modular **Step 4** firmware for the `ESP-12E` (`nodemcuv2`) running in **STA (Station)** mode with a **LittleFS**-hosted light-theme control panel for realtime `DHT22` telemetry + time graph, `L298N` 12 V LED PWM dimming, 4-Ch `SRD-05VDC-SL-C` relay control (`CH1` Pump, `CH2` Fan), and onboard LED control.

## 1. Architecture

```text
firmware/
├── AGENTS.md                 # Strict no-modify / no-build-unless-asked rule
├── platformio.ini            # nodemcuv2 (ESP-12E), LittleFS, DHT22 libs
├── data/                     # LittleFS static web UI (upload via: pio run -t uploadfs)
│   ├── index.html            # Semantic panel layout + expandable DHT22 graph drawer
│   ├── css/
│   │   └── styles.css        # Modern light-theme panel & tile styles
│   └── js/
│       ├── chart.js          # Zero-dependency HiDPI Canvas time-series renderer
│       └── app.js            # Panel controller, polling & DHT graph toggle
├── include/                  # Global config & pinout only
│   ├── pins.h                # Locked pin assignments + strapping-pin static_asserts
│   ├── config.h              # Hostname, port, poll intervals, EEPROM layout
│   └── secrets.h.example     # Wi-Fi & OTA credentials template (copy -> include/secrets.h)
└── src/
    ├── main.cpp              # Thin composition root
    ├── drivers/              # Hardware drivers (DHT22, LED status, PWM, Relay)
    │   ├── dht_service.h/.cpp
    │   ├── led_service.h/.cpp
    │   ├── pwm_output_service.h/.cpp
    │   └── relay_service.h/.cpp
    ├── storage/              # EEPROM & LittleFS persistence (500-entry logs)
    │   ├── eeprom_store.h
    │   ├── state_store.h/.cpp
    │   ├── wifi_config_store.h/.cpp
    │   └── log_service.h/.cpp
    └── network/              # Wi-Fi STA/AP, OTA updater & HTTP server
        ├── wifi_manager.h/.cpp
        ├── ota_service.h/.cpp
        └── web_server.h/.cpp
```

## 2. Wiring (`Step 4`)

| Component | NodeMCU Pin | GPIO | Notes |
|---|---:|---:|---|
| **Onboard Status LED** | `D4` (internal) | `GPIO 2` | Onboard (Active-LOW) |
| **`L298N` LED PWM (Ch B)** | **`D1`** | `GPIO 5` | `1 kHz` PWM · `LED+ → OUT4`, `LED- → OUT3`, `IN4 → D1`, `IN3 → GND`, `ENB` ON |
| **`L298N` Fan PWM (Ch A)** | **`D2`** | `GPIO 4` | `30–100 Hz` PWM (default `50 Hz`, live-adjustable) · `Fan+ → OUT1`, `Fan- → GND`, `IN1 → D2`, `ENA` ON |
| **`DHT22` (`AM2302`)** | **`D5`** | `GPIO 14` | Power from `3V3` + `GND` |
| **Pump Relay (`CH1`)** | **`D6`** | `GPIO 12` | `IN1 → D6` (Active-LOW), `JD-VCC = XL4015 5 V`, Logic `VCC = 3V3` (jumper removed; `CH2–CH4` spare) |

## 3. Flashing Firmware & Web UI (USB & Wireless OTA)

```powershell
# USB (first-time flash or recovery)
pio run -t upload
pio run -t uploadfs

# Wireless OTA over Wi-Fi (no USB cable needed!)
pio run -e nodemcuv2_ota -t upload
pio run -e nodemcuv2_ota -t uploadfs
```

> **Wireless Wi-Fi Provisioning:** Click the **Wi-Fi** chip in the panel header to scan & switch `2.4 GHz` networks (saved in EEPROM so `uploadfs` never erases them). If the saved router is unreachable for `25 s` at boot (or you hold the NodeMCU `FLASH` button for `4 s`), the board starts **`NAMAA-Setup`** (`namaa1234`) at `http://192.168.4.1/` automatically.

## 4. HTTP Endpoints

| Route | Method | Description |
|---|---|---|
| `/` | `GET` | Streams `/index.html` from LittleFS (`/css/styles.css`, `/js/app.js`) |
| `/api/status` | `GET` | JSON telemetry (`led`, `grow_led_pct`, `fan_pct`, `fan_freq_hz`, `pump_on`, `ip`, `rssi`, `uptime_s`, `free_heap`, `dht.{ok,temp_c,humidity_pct}`) |
| `/api/pins` | `GET` | Live NodeMCU V3 GPIO & power rail map sourced directly from `pins.h` |
| `/api/dht/history` | `GET` | Rolling 60-sample `DHT22` history (`samples: [[uptime_s, temp_c, hum_pct], ...]`) |
| `/api/grow-led?pct=0..100` | `POST` | Sets `L298N` Ch B 12 V LED PWM brightness (`1 kHz` on `D1`) |
| `/api/fan?pct=0..100&freq=30..100` | `POST` | Sets `L298N` Ch A 12 V Cooling Fan speed (`%`) and/or PWM frequency (`30–100 Hz` on `D2`) |
| `/api/relay?ch=pump&state=on\|off\|toggle` | `POST` | Switches Relay `CH1` (Pump on `D6`) |
| `/api/wifi/scan` | `GET` | Scans nearby `2.4 GHz` Wi-Fi networks |
| `/api/wifi` | `POST` | Saves new `ssid` & `password` to EEPROM and reboots |
| `/api/led?state=on\|off\|toggle` | `POST` | Sets or toggles the onboard LED and returns `{"led": true\|false}` |
