// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <memory>
#include <string>
#include <vector>

// Portable CPU description and load readers behind the CPU QML type, with one
// backend file per OS (cpumetrics_win.cpp, _mac.cpp, _linux.cpp).
//
// Qt-free like the rest of this library, so the Godot GDExtension can read the
// same numbers as the QML module. Fields a platform cannot answer stay empty or
// zero instead of being faked.
namespace ScreenPlaySysInfo {

struct CpuInfo {
    bool valid = false;
    std::string name;
    // Windows-only concept (came from WMI); empty elsewhere.
    std::string socketDesignation;
    int physicalCores = 0;
    int logicalCores = 0;
    // Nominal maximum clock in MHz. 0 when the platform does not publish one -
    // Apple Silicon notably does not.
    int maxClockSpeedMhz = 0;
    int l2CacheSize = 0; // bytes
    int l3CacheSize = 0; // bytes
};

// Static for the life of the process, so callers can cache the result.
CpuInfo readCpuInfo();

struct CpuLoad {
    bool valid = false;
    float totalUsage = 0.0f; // percent, 0..100
    // One entry per logical core, in core order. Empty when the platform has no
    // per-core counters available.
    std::vector<float> perCore;
};

// Load is a delta between two samples, so the reader keeps the previous one.
// Construct once and poll; the first read() only primes the counters and
// returns valid == false.
class CpuLoadReader {
public:
    CpuLoadReader();
    ~CpuLoadReader();
    CpuLoadReader(const CpuLoadReader&) = delete;
    CpuLoadReader& operator=(const CpuLoadReader&) = delete;

    CpuLoad read();

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace ScreenPlaySysInfo
