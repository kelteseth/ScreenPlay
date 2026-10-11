// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/systemmetrics.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace ScreenPlaySysInfo {

namespace {

    std::string trimmed(std::string_view text)
    {
        const auto begin = text.find_first_not_of(" \t\r\n");
        if (begin == std::string_view::npos)
            return { };
        const auto end = text.find_last_not_of(" \t\r\n");
        return std::string(text.substr(begin, end - begin + 1));
    }

    std::string readFirstLine(const std::filesystem::path& path)
    {
        std::ifstream file(path);
        if (!file)
            return { };
        std::string line;
        std::getline(file, line);
        return trimmed(line);
    }

    std::string readAll(const std::filesystem::path& path)
    {
        std::ifstream file(path);
        if (!file)
            return { };
        std::ostringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    // Parses a leading integer, returning false when the text does not start
    // with one. Used for /proc and /sys values, which are plain decimal.
    bool parseNumber(std::string_view text, long long& out)
    {
        const std::string value = trimmed(text);
        const auto* begin = value.data();
        const auto* end = begin + value.size();
        auto [pointer, error] = std::from_chars(begin, end, out);
        return error == std::errc() && pointer != begin;
    }

    // /proc/meminfo lists "MemTotal:  16316412 kB" style entries. Matches only at
    // a line start so "SwapTotal" cannot be found inside another key.
    uint64_t meminfoValueBytes(const std::string& contents, std::string_view key)
    {
        std::istringstream stream(contents);
        std::string line;
        while (std::getline(stream, line)) {
            const auto colon = line.find(':');
            if (colon == std::string::npos || std::string_view(line).substr(0, colon) != key)
                continue;

            long long kilobytes = 0;
            if (!parseNumber(std::string_view(line).substr(colon + 1), kilobytes) || kilobytes < 0)
                return 0;
            return uint64_t(kilobytes) * 1024;
        }
        return 0;
    }

    bool powerSupplyIs(const std::filesystem::path& entry, std::string_view type)
    {
        return readFirstLine(entry / "type") == type;
    }

} // namespace

MemoryStatus readMemoryStatus()
{
    MemoryStatus out;

    const std::string contents = readAll("/proc/meminfo");
    if (contents.empty())
        return out;

    const uint64_t total = meminfoValueBytes(contents, "MemTotal");
    if (total == 0)
        return out;

    // MemAvailable is the kernel's own estimate of what a new allocation could
    // get, which is far closer to "free" than MemFree (that ignores reclaimable
    // page cache). Fall back to MemFree on ancient kernels without the field.
    uint64_t available = meminfoValueBytes(contents, "MemAvailable");
    if (available == 0)
        available = meminfoValueBytes(contents, "MemFree");

    out.valid = true;
    out.totalPhysical = total;
    out.usedPhysical = available < total ? total - available : 0;
    out.usagePercent = float(double(out.usedPhysical) / double(total) * 100.0);

    const uint64_t swapTotal = meminfoValueBytes(contents, "SwapTotal");
    const uint64_t swapFree = meminfoValueBytes(contents, "SwapFree");
    out.totalPaging = swapTotal;
    out.usedPaging = swapFree < swapTotal ? swapTotal - swapFree : 0;

    // totalVirtual/usedVirtual stay 0: Linux has no equivalent of the Windows
    // per-process virtual address space counters this type exposes.
    return out;
}

BatteryStatus readBatteryStatus()
{
    BatteryStatus out;

    const std::filesystem::path root = "/sys/class/power_supply";
    std::error_code error;
    if (!std::filesystem::is_directory(root, error))
        return out;

    out.valid = true;
    bool sawMains = false;

    for (const auto& entry : std::filesystem::directory_iterator(root, error)) {
        const auto& path = entry.path();

        if (powerSupplyIs(path, "Mains")) {
            sawMains = true;
            if (readFirstLine(path / "online") == "1")
                out.acConnected = true;
            continue;
        }

        if (!powerSupplyIs(path, "Battery") || out.hasBattery)
            continue;

        // Wireless mice and game controllers report type Battery too; only
        // scope "Device" tells them apart from the system battery.
        if (readFirstLine(path / "scope") == "Device")
            continue;

        long long capacity = 0;
        if (!parseNumber(readFirstLine(path / "capacity"), capacity))
            continue;

        out.hasBattery = true;
        out.percent = int(capacity);

        const std::string status = readFirstLine(path / "status");
        out.charging = status == "Charging";
        if (status == "Full")
            out.acConnected = true;

        // Runtime is only meaningful while discharging, matching the Windows and
        // macOS backends. Drivers expose either the current/charge pair or the
        // power/energy pair; leave the estimate unknown when neither is there.
        if (status != "Discharging")
            continue;
        long long rate = 0;
        long long remaining = 0;
        if ((parseNumber(readFirstLine(path / "current_now"), rate) && rate > 0
                && parseNumber(readFirstLine(path / "charge_now"), remaining) && remaining > 0)
            || (parseNumber(readFirstLine(path / "power_now"), rate) && rate > 0
                && parseNumber(readFirstLine(path / "energy_now"), remaining) && remaining > 0)) {
            out.secondsLeft = int((double(remaining) / double(rate)) * 3600.0);
        }
    }

    if (!sawMains && !out.hasBattery)
        out.acConnected = true;
    return out;
}

int64_t readUptimeSeconds()
{
    // /proc/uptime is "<seconds since boot> <seconds idle>".
    const std::string line = readFirstLine("/proc/uptime");
    if (line.empty())
        return -1;

    try {
        return int64_t(std::stod(line));
    } catch (const std::exception&) {
        return -1;
    }
}

} // namespace ScreenPlaySysInfo
