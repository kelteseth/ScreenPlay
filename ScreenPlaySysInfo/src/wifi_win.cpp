// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "wifibackend.h"

#include <QLoggingCategory>

#include <windows.h>
#include <wlanapi.h>

Q_LOGGING_CATEGORY(sysInfoWifiWin, "screenplay.sysinfo.wifi")

namespace ScreenPlaySysInfo::WifiBackend {

Snapshot read()
{
    Snapshot snapshot;
    HANDLE client = nullptr;
    DWORD negotiatedVersion = 0;
    if (const DWORD result = WlanOpenHandle(2, nullptr, &negotiatedVersion, &client); result != ERROR_SUCCESS) {
        // ERROR_SERVICE_NOT_ACTIVE: no WLAN AutoConfig service, i.e. no Wi-Fi
        // hardware on most desktops. Not worth a warning every poll.
        if (result != ERROR_SERVICE_NOT_ACTIVE)
            qCWarning(sysInfoWifiWin) << "WlanOpenHandle failed:" << result;
        return snapshot;
    }

    PWLAN_INTERFACE_INFO_LIST interfaces = nullptr;
    if (WlanEnumInterfaces(client, nullptr, &interfaces) != ERROR_SUCCESS || !interfaces) {
        WlanCloseHandle(client, nullptr);
        return snapshot;
    }

    for (DWORD i = 0; i < interfaces->dwNumberOfItems; ++i) {
        const WLAN_INTERFACE_INFO& info = interfaces->InterfaceInfo[i];
        const bool connected = info.isState == wlan_interface_state_connected;
        // Prefer the first connected adapter, else report the first one.
        if (snapshot.hasAdapter && !connected)
            continue;
        snapshot = { };
        snapshot.hasAdapter = true;
        snapshot.interfaceName = QString::fromWCharArray(info.strInterfaceDescription);
        snapshot.connected = connected;
        if (!connected)
            continue;

        DWORD size = 0;
        PWLAN_CONNECTION_ATTRIBUTES connection = nullptr;
        const DWORD queryResult = WlanQueryInterface(client, &info.InterfaceGuid, wlan_intf_opcode_current_connection,
            nullptr, &size, reinterpret_cast<PVOID*>(&connection), nullptr);
        if (queryResult == ERROR_SUCCESS && connection) {
            const DOT11_SSID& ssid = connection->wlanAssociationAttributes.dot11Ssid;
            snapshot.ssid = QString::fromUtf8(reinterpret_cast<const char*>(ssid.ucSSID), ssid.uSSIDLength);
            snapshot.signalPercent = static_cast<int>(connection->wlanAssociationAttributes.wlanSignalQuality);
            WlanFreeMemory(connection);
        } else if (queryResult == ERROR_ACCESS_DENIED) {
            snapshot.ssidRestricted = true;
        }

        PLONG rssi = nullptr;
        if (WlanQueryInterface(client, &info.InterfaceGuid, wlan_intf_opcode_rssi, nullptr, &size,
                reinterpret_cast<PVOID*>(&rssi), nullptr)
                == ERROR_SUCCESS
            && rssi) {
            snapshot.rssiDbm = static_cast<int>(*rssi);
            WlanFreeMemory(rssi);
        }
        if (snapshot.signalPercent < 0)
            snapshot.signalPercent = percentFromRssi(snapshot.rssiDbm);
        break;
    }

    WlanFreeMemory(interfaces);
    WlanCloseHandle(client, nullptr);
    return snapshot;
}

}
