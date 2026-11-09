// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/systemmetrics.h"

#include <algorithm>

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/ps/IOPSKeys.h>
#include <IOKit/ps/IOPowerSources.h>
#include <mach/mach.h>
#include <mach/mach_host.h>
#include <sys/sysctl.h>
#include <sys/time.h>

namespace ScreenPlaySysInfo {

namespace {

    template <typename T>
    bool sysctlValue(const char* name, T& out)
    {
        size_t size = sizeof(T);
        return sysctlbyname(name, &out, &size, nullptr, 0) == 0 && size == sizeof(T);
    }

    // Reads an int out of a CFDictionary entry, leaving `out` untouched when the
    // key is missing or holds another type.
    bool cfDictInt(CFDictionaryRef dict, CFStringRef key, int& out)
    {
        const void* value = CFDictionaryGetValue(dict, key);
        if (!value || CFGetTypeID(value) != CFNumberGetTypeID())
            return false;
        return CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &out);
    }

    bool cfDictBool(CFDictionaryRef dict, CFStringRef key, bool& out)
    {
        const void* value = CFDictionaryGetValue(dict, key);
        if (!value || CFGetTypeID(value) != CFBooleanGetTypeID())
            return false;
        out = CFBooleanGetValue(static_cast<CFBooleanRef>(value));
        return true;
    }

} // namespace

MemoryStatus readMemoryStatus()
{
    MemoryStatus out;

    uint64_t totalPhysical = 0;
    if (!sysctlValue("hw.memsize", totalPhysical) || totalPhysical == 0)
        return out;

    vm_statistics64_data_t vm { };
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64,
            reinterpret_cast<host_info64_t>(&vm), &count)
        != KERN_SUCCESS)
        return out;

    vm_size_t pageSize = 0;
    if (host_page_size(mach_host_self(), &pageSize) != KERN_SUCCESS || pageSize == 0)
        return out;

    // Match what Activity Monitor calls "Memory Used": app memory plus wired
    // plus compressed. Free and inactive pages are reclaimable, so counting
    // them as used would show a Mac as permanently full.
    const uint64_t used = (uint64_t(vm.internal_page_count) + uint64_t(vm.wire_count)
                              + uint64_t(vm.compressor_page_count))
        * uint64_t(pageSize);

    out.valid = true;
    out.totalPhysical = totalPhysical;
    out.usedPhysical = std::min(used, uint64_t(totalPhysical));
    out.usagePercent = float(double(out.usedPhysical) / double(totalPhysical) * 100.0);

    // macOS swaps into a dynamically grown file rather than a fixed page file.
    xsw_usage swap { };
    if (sysctlValue("vm.swapusage", swap)) {
        out.totalPaging = swap.xsu_total;
        out.usedPaging = swap.xsu_used;
    }

    // There is no useful per-process virtual address space total to report here,
    // so totalVirtual/usedVirtual stay 0 (unknown).
    return out;
}

BatteryStatus readBatteryStatus()
{
    BatteryStatus out;

    CFTypeRef blob = IOPSCopyPowerSourcesInfo();
    if (!blob)
        return out;

    CFArrayRef sources = IOPSCopyPowerSourcesList(blob);
    if (!sources) {
        CFRelease(blob);
        return out;
    }

    out.valid = true;
    // A Mac with no power source entry is a desktop running off the wall.
    out.acConnected = true;

    const CFIndex count = CFArrayGetCount(sources);
    for (CFIndex i = 0; i < count; ++i) {
        CFDictionaryRef description = IOPSGetPowerSourceDescription(
            blob, CFArrayGetValueAtIndex(sources, i));
        if (!description)
            continue;

        int current = -1;
        int max = -1;
        if (!cfDictInt(description, CFSTR(kIOPSCurrentCapacityKey), current)
            || !cfDictInt(description, CFSTR(kIOPSMaxCapacityKey), max) || max <= 0)
            continue;

        out.hasBattery = true;
        out.percent = int((double(current) / double(max)) * 100.0 + 0.5);

        bool charging = false;
        if (cfDictBool(description, CFSTR(kIOPSIsChargingKey), charging))
            out.charging = charging;

        const void* state = CFDictionaryGetValue(description, CFSTR(kIOPSPowerSourceStateKey));
        if (state && CFGetTypeID(state) == CFStringGetTypeID()) {
            out.acConnected = CFStringCompare(static_cast<CFStringRef>(state),
                                  CFSTR(kIOPSACPowerValue), 0)
                == kCFCompareEqualTo;
        }
        break; // first real battery wins, matching the Windows aggregate view
    }

    if (out.hasBattery) {
        // Returns seconds, or one of the kIOPSTimeRemaining* sentinels.
        const CFTimeInterval remaining = IOPSGetTimeRemainingEstimate();
        if (remaining != kIOPSTimeRemainingUnknown && remaining != kIOPSTimeRemainingUnlimited)
            out.secondsLeft = int(remaining);
    }

    CFRelease(sources);
    CFRelease(blob);
    return out;
}

int64_t readUptimeSeconds()
{
    timeval bootTime { };
    size_t size = sizeof(bootTime);
    int mib[2] = { CTL_KERN, KERN_BOOTTIME };
    if (sysctl(mib, 2, &bootTime, &size, nullptr, 0) != 0 || bootTime.tv_sec == 0)
        return -1;

    timeval now { };
    if (gettimeofday(&now, nullptr) != 0)
        return -1;

    const int64_t seconds = int64_t(now.tv_sec) - int64_t(bootTime.tv_sec);
    return seconds >= 0 ? seconds : -1;
}

} // namespace ScreenPlaySysInfo
