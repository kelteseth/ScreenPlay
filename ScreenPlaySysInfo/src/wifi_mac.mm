// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "wifibackend.h"

#import <CoreWLAN/CoreWLAN.h>

namespace ScreenPlaySysInfo::WifiBackend {

Snapshot read()
{
    Snapshot snapshot;
    @autoreleasepool {
        CWInterface* interface = [[CWWiFiClient sharedWiFiClient] interface];
        if (!interface)
            return snapshot;
        snapshot.hasAdapter = true;
        snapshot.interfaceName = QString::fromNSString(interface.interfaceName);
        if (!interface.powerOn)
            return snapshot;

        // rssiValue is 0 while not associated. ssid is nil both then and when
        // the app lacks location access, so the RSSI is what tells them apart.
        const NSInteger rssi = interface.rssiValue;
        NSString* ssid = interface.ssid;
        snapshot.connected = ssid != nil || rssi != 0;
        if (!snapshot.connected)
            return snapshot;
        snapshot.rssiDbm = static_cast<int>(rssi);
        snapshot.signalPercent = percentFromRssi(snapshot.rssiDbm);
        if (ssid)
            snapshot.ssid = QString::fromNSString(ssid);
        else
            snapshot.ssidRestricted = true;
    }
    return snapshot;
}

}
