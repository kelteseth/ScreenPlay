// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/networkmetrics.h"

#include <filesystem>
#include <fstream>
#include <net/if.h>
#include <string>

namespace ScreenPlaySysInfo {

namespace {

    std::string readFirstLine(const std::filesystem::path& path)
    {
        std::ifstream file(path);
        if (!file)
            return { };
        std::string line;
        std::getline(file, line);
        const auto end = line.find_last_not_of(" \t\r\n");
        return end == std::string::npos ? std::string { } : line.substr(0, end + 1);
    }

    bool readCounter(const std::filesystem::path& path, uint64_t& out)
    {
        const std::string text = readFirstLine(path);
        if (text.empty())
            return false;
        try {
            out = std::stoull(text);
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }

} // namespace

NetworkStats readNetworkStats(uint32_t interfaceIndex)
{
    NetworkStats out;
    if (interfaceIndex == 0)
        return out;

    char name[IF_NAMESIZE] = { };
    if (!if_indextoname(interfaceIndex, name))
        return out;

    const std::filesystem::path statistics = std::filesystem::path("/sys/class/net") / name / "statistics";
    uint64_t received = 0;
    uint64_t sent = 0;
    if (!readCounter(statistics / "rx_bytes", received) || !readCounter(statistics / "tx_bytes", sent))
        return out;

    out.valid = true;
    out.bytesReceived = received;
    out.bytesSent = sent;
    // operstate reads "up", "down", "unknown", ... Loopback and some virtual
    // devices report "unknown" while still carrying traffic, so treat anything
    // that is not explicitly down as up.
    out.isUp = readFirstLine(std::filesystem::path("/sys/class/net") / name / "operstate") != "down";
    return out;
}

} // namespace ScreenPlaySysInfo
