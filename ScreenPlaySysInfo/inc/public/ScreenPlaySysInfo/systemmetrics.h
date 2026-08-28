// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <cstdint>

// Portable readers for the cheap system counters behind the RAM, Battery and
// Uptime QML types. One backend file per OS (systemmetrics_win.cpp, _mac.cpp,
// _linux.cpp) keeps those classes free of platform code, the same way the audio
// capture backends in this module are split.
//
// Deliberately Qt-free (plain C++ plus the OS APIs) so the Godot GDExtension,
// which cannot link Qt, can use the exact same readers as the QML module - the
// same split as ScreenPlayCoreIpcLib.
//
// Anything a platform cannot answer stays at the documented unknown value
// (`valid == false`, -1, or 0) instead of being faked, so QML can hide the
// affected widget rather than show a wrong number.
namespace ScreenPlaySysInfo {

struct MemoryStatus {
    bool valid = false;
    uint64_t totalPhysical = 0;
    uint64_t usedPhysical = 0;
    // Swap on Unix. Zero when the system reports no swap.
    uint64_t totalPaging = 0;
    uint64_t usedPaging = 0;
    // Windows-only concept, zero elsewhere.
    uint64_t totalVirtual = 0;
    uint64_t usedVirtual = 0;
    // Physical memory load in percent, -1 when unknown.
    float usagePercent = -1.0f;
};
MemoryStatus readMemoryStatus();

struct BatteryStatus {
    bool valid = false;
    bool hasBattery = false;
    int percent = -1;
    bool charging = false;
    bool acConnected = false;
    int secondsLeft = -1;
};
BatteryStatus readBatteryStatus();

// Seconds since boot, or -1 when unknown.
int64_t readUptimeSeconds();

} // namespace ScreenPlaySysInfo
