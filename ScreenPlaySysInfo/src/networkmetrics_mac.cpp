// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/networkmetrics.h"

#include <cstdlib>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <sys/sysctl.h>
#include <vector>

namespace ScreenPlaySysInfo {

NetworkStats readNetworkStats(uint32_t interfaceIndex)
{
    NetworkStats out;
    if (interfaceIndex == 0)
        return out;

    // NET_RT_IFLIST2 rather than getifaddrs(): if_msghdr2 carries an if_data64
    // with 64-bit counter fields, where the if_data behind getifaddrs is 32-bit.
    //
    // Caveat measured on macOS 26: the kernel still fills those 64-bit fields
    // from a 32-bit source, so a busy interface wraps every 4 GB and reads lower
    // than `netstat -ib`. Nothing public exposes the untruncated value (there is
    // no BSD net.link.generic.ifdata here), so callers must tolerate the wrap -
    // NetworkInterface::updateStats drops any sample where a counter moved
    // backwards rather than emitting a bogus speed spike.
    int mib[6] = { CTL_NET, PF_ROUTE, 0, 0, NET_RT_IFLIST2, 0 };

    size_t length = 0;
    if (sysctl(mib, 6, nullptr, &length, nullptr, 0) != 0 || length == 0)
        return out;

    std::vector<char> buffer(length);
    if (sysctl(mib, 6, buffer.data(), &length, nullptr, 0) != 0)
        return out;

    char* cursor = buffer.data();
    char* const end = buffer.data() + length;
    while (cursor + sizeof(if_msghdr) <= end) {
        auto* header = reinterpret_cast<if_msghdr*>(cursor);
        if (header->ifm_msglen == 0)
            break;
        char* const next = cursor + header->ifm_msglen;

        if (header->ifm_type == RTM_IFINFO2) {
            const auto* entry = reinterpret_cast<if_msghdr2*>(cursor);
            if (entry->ifm_index == interfaceIndex) {
                out.valid = true;
                out.bytesReceived = entry->ifm_data.ifi_ibytes;
                out.bytesSent = entry->ifm_data.ifi_obytes;
                out.isUp = (entry->ifm_flags & IFF_UP) != 0 && (entry->ifm_flags & IFF_RUNNING) != 0;
                break;
            }
        }

        cursor = next;
    }

    return out;
}

} // namespace ScreenPlaySysInfo
