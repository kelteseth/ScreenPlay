// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <cstdint>

// Per-interface byte counters behind the NetworkInterface QML type, with one
// backend file per OS (networkmetrics_win.cpp, _mac.cpp, _linux.cpp).
//
// Only the counters need native code; picking which interface to watch is done
// portably with QNetworkInterface on the Qt side. Qt-free like the rest of this
// library so the Godot extension can read the same numbers.
namespace ScreenPlaySysInfo {

struct NetworkStats {
    bool valid = false;
    // Cumulative since boot, not a delta - callers difference two samples.
    uint64_t bytesReceived = 0;
    uint64_t bytesSent = 0;
    bool isUp = false;
};

// `interfaceIndex` is the OS interface index, matching QNetworkInterface::index().
// Returns valid == false when the index is unknown or 0.
NetworkStats readNetworkStats(uint32_t interfaceIndex);

} // namespace ScreenPlaySysInfo
