// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Per-adapter GPU load behind the GPU QML type, with one backend file per OS
// (gpumetrics_win.cpp, _mac.cpp, _linux.cpp). All of them use vendor-neutral OS
// interfaces where one exists, so no vendor SDK is needed at build time.
//
// Qt-free like the rest of this library, so the Godot GDExtension can read the
// same numbers as the QML module.
namespace ScreenPlaySysInfo {

struct GpuLoad {
    std::string name;
    // Busiest engine in percent, 0..100. Matches what Task Manager and Activity
    // Monitor show. Only meaningful when hasUsage is true: some drivers (Intel
    // on Linux, for one) publish no unprivileged busy counter.
    bool hasUsage = false;
    float usage = 0.0f;
    // Bytes. 0 when unknown. Integrated GPUs share system memory, so their
    // total is often 0 or a small carve-out.
    uint64_t memoryUsed = 0;
    uint64_t memoryTotal = 0;
};

// Some counters are deltas between two samples, so the reader keeps state.
// Construct once and poll; the first read() may report hasUsage == false.
class GpuLoadReader {
public:
    GpuLoadReader();
    ~GpuLoadReader();
    GpuLoadReader(const GpuLoadReader&) = delete;
    GpuLoadReader& operator=(const GpuLoadReader&) = delete;

    // One entry per hardware adapter. Software renderers are left out.
    std::vector<GpuLoad> read();

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace ScreenPlaySysInfo
