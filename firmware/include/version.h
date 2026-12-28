#pragma once

// Single source of truth for NAMAA firmware & LittleFS web UI versions.
// Bump FIRMWARE_VERSION on any C++ change; bump FILESYSTEM_VERSION only when
// files under firmware/data/ change (flashing LittleFS clears /logs.jsonl).
// Record every change in firmware/CHANGELOG.md.

constexpr char FIRMWARE_VERSION[]   = "1.2.5";
constexpr char FILESYSTEM_VERSION[] = "1.2.3";
