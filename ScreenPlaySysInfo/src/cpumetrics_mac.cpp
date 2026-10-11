// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/cpumetrics.h"

#include <algorithm>
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <mach/processor_info.h>
#include <sys/sysctl.h>

namespace ScreenPlaySysInfo {

namespace {

    template <typename T>
    bool sysctlValue(const char* name, T& out)
    {
        size_t size = sizeof(T);
        return sysctlbyname(name, &out, &size, nullptr, 0) == 0 && size == sizeof(T);
    }

    std::string sysctlString(const char* name)
    {
        size_t size = 0;
        if (sysctlbyname(name, nullptr, &size, nullptr, 0) != 0 || size == 0)
            return { };
        std::string value(size, '\0');
        if (sysctlbyname(name, value.data(), &size, nullptr, 0) != 0)
            return { };
        // sysctl reports the size including the trailing NUL.
        if (!value.empty() && value.back() == '\0')
            value.pop_back();
        return value;
    }

} // namespace

CpuInfo readCpuInfo()
{
    CpuInfo out;
    out.name = sysctlString("machdep.cpu.brand_string");

    int32_t physical = 0;
    if (sysctlValue("hw.physicalcpu", physical))
        out.physicalCores = physical;
    int32_t logical = 0;
    if (sysctlValue("hw.logicalcpu", logical))
        out.logicalCores = logical;

    // Intel Macs publish a nominal max frequency; Apple Silicon does not, so the
    // clock stays 0 there rather than reporting something invented.
    uint64_t frequency = 0;
    if (sysctlValue("hw.cpufrequency_max", frequency) && frequency > 0)
        out.maxClockSpeedMhz = int(frequency / 1'000'000);

    int64_t l2 = 0;
    if (sysctlValue("hw.l2cachesize", l2))
        out.l2CacheSize = int(l2);
    int64_t l3 = 0;
    if (sysctlValue("hw.l3cachesize", l3))
        out.l3CacheSize = int(l3);

    out.valid = !out.name.empty() || out.logicalCores > 0;
    return out;
}

struct CpuLoadReader::Impl {
    // Previous per-core tick totals, indexed by logical core.
    std::vector<uint64_t> previousBusy;
    std::vector<uint64_t> previousTotal;
};

CpuLoadReader::CpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

CpuLoadReader::~CpuLoadReader() = default;

CpuLoad CpuLoadReader::read()
{
    CpuLoad out;

    natural_t cpuCount = 0;
    processor_info_array_t info = nullptr;
    mach_msg_type_number_t infoCount = 0;
    if (host_processor_info(mach_host_self(), PROCESSOR_CPU_LOAD_INFO, &cpuCount, &info, &infoCount)
        != KERN_SUCCESS)
        return out;

    const auto* load = reinterpret_cast<processor_cpu_load_info_data_t*>(info);

    std::vector<uint64_t> busy(cpuCount, 0);
    std::vector<uint64_t> total(cpuCount, 0);
    for (natural_t i = 0; i < cpuCount; ++i) {
        const uint64_t user = load[i].cpu_ticks[CPU_STATE_USER];
        const uint64_t system = load[i].cpu_ticks[CPU_STATE_SYSTEM];
        const uint64_t nice = load[i].cpu_ticks[CPU_STATE_NICE];
        const uint64_t idle = load[i].cpu_ticks[CPU_STATE_IDLE];
        busy[i] = user + system + nice;
        total[i] = busy[i] + idle;
    }

    vm_deallocate(mach_task_self(), vm_address_t(info), vm_size_t(infoCount) * sizeof(int));

    // The first sample has nothing to diff against.
    if (d->previousTotal.size() != busy.size()) {
        d->previousBusy = std::move(busy);
        d->previousTotal = std::move(total);
        return out;
    }

    uint64_t busyDelta = 0;
    uint64_t totalDelta = 0;
    out.perCore.reserve(busy.size());
    for (size_t i = 0; i < busy.size(); ++i) {
        const uint64_t coreBusy = busy[i] - d->previousBusy[i];
        const uint64_t coreTotal = total[i] - d->previousTotal[i];
        out.perCore.push_back(coreTotal > 0
                ? std::clamp(float(double(coreBusy) / double(coreTotal) * 100.0), 0.0f, 100.0f)
                : 0.0f);
        busyDelta += coreBusy;
        totalDelta += coreTotal;
    }

    d->previousBusy = std::move(busy);
    d->previousTotal = std::move(total);

    if (totalDelta == 0)
        return out;

    out.valid = true;
    out.totalUsage = std::clamp(float(double(busyDelta) / double(totalDelta) * 100.0), 0.0f, 100.0f);
    return out;
}

} // namespace ScreenPlaySysInfo
