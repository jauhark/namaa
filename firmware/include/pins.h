#pragma once

#include <Arduino.h>

// ============================================================================
// NAMAA Bench Prototype — Locked ESP-12E (NodeMCU V3) Pin Assignments
//
// Boot-strapping pins D3 (GPIO0), D4 (GPIO2 external), and D8 (GPIO15) are
// kept free of external loads so flashing and boot stay reliable.
// ============================================================================

// Onboard blue status LED (internal on ESP-12E module, Active-LOW)
constexpr uint8_t PIN_ONBOARD_LED = LED_BUILTIN;  // GPIO2

// Grow Light 12 V LED Strip -> L298N Ch B IN4 (1 kHz PWM, ENB jumper ON, IN3 = GND)
constexpr uint8_t PIN_LED_PWM     = D1;           // GPIO5

// Cooling Fan 12 V 2-Wire Brushless -> L298N Ch A IN1 (30-100 Hz PWM, ENA ON, Fan+ = OUT1, Fan- = GND)
constexpr uint8_t PIN_FAN_PWM     = D2;           // GPIO4

// DHT22 (AM2302) Air Temperature & Humidity -> DAT/OUT (powered from 3V3)
constexpr uint8_t PIN_DHT22       = D5;           // GPIO14

// 4-Ch SRD-05VDC-SL-C Opto-Isolated Relay Board -> IN1 (Active-LOW: LOW = ON)
// JD-VCC = XL4015 5 V, Logic VCC = NodeMCU 3V3 (jumper removed)
constexpr uint8_t PIN_PUMP_RELAY  = D6;           // GPIO12

static_assert(PIN_LED_PWM != 0 && PIN_LED_PWM != 2 && PIN_LED_PWM != 15,
              "Strapping pin conflict on PIN_LED_PWM");
static_assert(PIN_FAN_PWM != 0 && PIN_FAN_PWM != 2 && PIN_FAN_PWM != 15,
              "Strapping pin conflict on PIN_FAN_PWM");
static_assert(PIN_DHT22 != 0 && PIN_DHT22 != 2 && PIN_DHT22 != 15,
              "Strapping pin conflict on PIN_DHT22");
static_assert(PIN_PUMP_RELAY != 0 && PIN_PUMP_RELAY != 2 && PIN_PUMP_RELAY != 15,
              "Strapping pin conflict on PIN_PUMP_RELAY");
