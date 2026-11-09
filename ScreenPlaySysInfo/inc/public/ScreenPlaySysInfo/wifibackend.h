// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QString>

// Per-OS readers behind the WiFi QML type: wifi_win.cpp (WLAN API), wifi_mac.mm
// (CoreWLAN) and wifi_linux.cpp (NetworkManager over D-Bus, falling back to
// /proc/net/wireless). Called from a worker thread.
namespace ScreenPlaySysInfo::WifiBackend {

struct Snapshot {
    bool hasAdapter = false;
    bool connected = false;
    QString interfaceName;
    QString ssid;
    // Windows 11 24H2 and macOS 14 only reveal the network name to apps the
    // user granted location access, so a connected adapter can have no SSID.
    bool ssidRestricted = false;
    int signalPercent = -1;
    // 0 when unknown.
    int rssiDbm = 0;
};

Snapshot read();

// Most platforms only report one of the two; the usual linear mapping of
// -100 dBm to 0 % and -50 dBm to 100 %.
inline int percentFromRssi(int rssiDbm)
{
    if (rssiDbm >= 0)
        return -1;
    const int percent = 2 * (rssiDbm + 100);
    return percent < 0 ? 0 : (percent > 100 ? 100 : percent);
}

} // namespace ScreenPlaySysInfo::WifiBackend
