// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/networkmetrics.h"

#include <winsock2.h>

// ws2ipdef.h must precede iphlpapi.h/netioapi.h: netioapi.h only declares
// MIB_IF_ROW2 and GetIfEntry2 when _WS2IPDEF_ is already defined.
#include <ws2ipdef.h>

#include <iphlpapi.h>
#include <netioapi.h>

namespace ScreenPlaySysInfo {

NetworkStats readNetworkStats(uint32_t interfaceIndex)
{
    NetworkStats out;
    if (interfaceIndex == 0)
        return out;

    MIB_IF_ROW2 row = { };
    row.InterfaceIndex = interfaceIndex;
    if (GetIfEntry2(&row) != NO_ERROR)
        return out;

    out.valid = true;
    out.bytesReceived = row.InOctets;
    out.bytesSent = row.OutOctets;
    out.isUp = row.OperStatus == IfOperStatusUp;
    return out;
}

} // namespace ScreenPlaySysInfo
