// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/cpumetrics.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <utility>

namespace ScreenPlaySysInfo {

namespace {

    std::string trimmed(const std::string& text)
    {
        const auto begin = text.find_first_not_of(" \t\r\n");
        if (begin == std::string::npos)
            return { };
        const auto end = text.find_last_not_of(" \t\r\n");
        return text.substr(begin, end - begin + 1);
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

    // "model name\t: AMD Ryzen 9" -> {"model name", "AMD Ryzen 9"}
    std::pair<std::string, std::string> splitCpuinfoLine(const std::string& line)
    {
        const auto colon = line.find(':');
        if (colon == std::string::npos)
            return { };
        return { trimmed(line.substr(0, colon)), trimmed(line.substr(colon + 1)) };
    }

    // Cache sizes come as "512K" / "32M" under /sys.
    int parseCacheSize(const std::string& text)
    {
        if (text.empty())
            return 0;
        try {
            const long value = std::stol(text);
            switch (text.back()) {
            case 'K':
            case 'k':
                return int(value * 1024);
            case 'M':
            case 'm':
                return int(value * 1024 * 1024);
            default:
                return int(value);
            }
        } catch (const std::exception&) {
            return 0;
        }
    }

    void readCacheSizes(CpuInfo& out)
    {
        const std::filesystem::path base = "/sys/devices/system/cpu/cpu0/cache";
        std::error_code error;
        if (!std::filesystem::is_directory(base, error))
            return;

        for (const auto& entry : std::filesystem::directory_iterator(base, error)) {
            const std::string level = readFirstLine(entry.path() / "level");
            const int size = parseCacheSize(readFirstLine(entry.path() / "size"));
            if (size <= 0)
                continue;
            if (level == "2" && out.l2CacheSize == 0)
                out.l2CacheSize = size;
            else if (level == "3" && out.l3CacheSize == 0)
                out.l3CacheSize = size;
        }
    }

} // namespace

CpuInfo readCpuInfo()
{
    CpuInfo out;

    std::ifstream cpuinfo("/proc/cpuinfo");
    if (!cpuinfo)
        return out;

    // A physical core is identified by the (physical id, core id) pair; counting
    // distinct pairs avoids counting hyperthreads twice.
    std::set<std::pair<std::string, std::string>> physicalCores;
    std::string currentPhysicalId;
    std::string currentCoreId;
    double maxMhz = 0.0;

    std::string line;
    while (std::getline(cpuinfo, line)) {
        if (line.empty()) { // blank line terminates one processor block
            if (!currentCoreId.empty())
                physicalCores.insert({ currentPhysicalId, currentCoreId });
            currentPhysicalId.clear();
            currentCoreId.clear();
            continue;
        }

        const auto [key, value] = splitCpuinfoLine(line);
        if (key == "processor")
            ++out.logicalCores;
        else if (key == "model name" && out.name.empty())
            out.name = value;
        else if (key == "physical id")
            currentPhysicalId = value;
        else if (key == "core id")
            currentCoreId = value;
        else if (key == "cpu MHz") {
            try {
                maxMhz = std::max(maxMhz, std::stod(value));
            } catch (const std::exception&) {
            }
        }
    }
    if (!currentCoreId.empty())
        physicalCores.insert({ currentPhysicalId, currentCoreId });

    out.physicalCores = physicalCores.empty() ? out.logicalCores : int(physicalCores.size());

    // Prefer the advertised maximum over the momentary "cpu MHz" reading, which
    // drifts with frequency scaling.
    const std::string maxFreqKhz = readFirstLine("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq");
    if (!maxFreqKhz.empty()) {
        try {
            out.maxClockSpeedMhz = int(std::stol(maxFreqKhz) / 1000);
        } catch (const std::exception&) {
        }
    }
    if (out.maxClockSpeedMhz == 0 && maxMhz > 0.0)
        out.maxClockSpeedMhz = int(maxMhz);

    readCacheSizes(out);

    out.valid = !out.name.empty() || out.logicalCores > 0;
    return out;
}

struct CpuLoadReader::Impl {
    std::vector<uint64_t> previousBusy;
    std::vector<uint64_t> previousTotal;
    uint64_t previousTotalBusy = 0;
    uint64_t previousTotalAll = 0;
    bool primed = false;
};

CpuLoadReader::CpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

CpuLoadReader::~CpuLoadReader() = default;

CpuLoad CpuLoadReader::read()
{
    CpuLoad out;

    std::ifstream stat("/proc/stat");
    if (!stat)
        return out;

    // /proc/stat starts with an aggregate "cpu" line, then "cpu0".."cpuN".
    // Fields: user nice system idle iowait irq softirq steal ...
    uint64_t aggregateBusy = 0;
    uint64_t aggregateAll = 0;
    std::vector<uint64_t> busy;
    std::vector<uint64_t> total;

    std::string line;
    while (std::getline(stat, line)) {
        if (line.compare(0, 3, "cpu") != 0)
            break; // cpu lines are always first

        std::istringstream stream(line);
        std::string label;
        stream >> label;

        uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
        stream >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;

        // iowait is time waiting, not working: counting it as busy would pin a
        // disk-bound machine at 100%.
        const uint64_t lineBusy = user + nice + system + irq + softirq + steal;
        const uint64_t lineAll = lineBusy + idle + iowait;

        if (label == "cpu") {
            aggregateBusy = lineBusy;
            aggregateAll = lineAll;
        } else {
            busy.push_back(lineBusy);
            total.push_back(lineAll);
        }
    }

    if (aggregateAll == 0)
        return out;

    if (!d->primed || d->previousTotal.size() != busy.size()) {
        d->previousBusy = std::move(busy);
        d->previousTotal = std::move(total);
        d->previousTotalBusy = aggregateBusy;
        d->previousTotalAll = aggregateAll;
        d->primed = true;
        return out;
    }

    out.perCore.reserve(busy.size());
    for (size_t i = 0; i < busy.size(); ++i) {
        const uint64_t coreBusy = busy[i] - d->previousBusy[i];
        const uint64_t coreTotal = total[i] - d->previousTotal[i];
        out.perCore.push_back(coreTotal > 0
                ? std::clamp(float(double(coreBusy) / double(coreTotal) * 100.0), 0.0f, 100.0f)
                : 0.0f);
    }

    const uint64_t busyDelta = aggregateBusy - d->previousTotalBusy;
    const uint64_t allDelta = aggregateAll - d->previousTotalAll;

    d->previousBusy = std::move(busy);
    d->previousTotal = std::move(total);
    d->previousTotalBusy = aggregateBusy;
    d->previousTotalAll = aggregateAll;

    if (allDelta == 0)
        return out;

    out.valid = true;
    out.totalUsage = std::clamp(float(double(busyDelta) / double(allDelta) * 100.0), 0.0f, 100.0f);
    return out;
}

} // namespace ScreenPlaySysInfo
