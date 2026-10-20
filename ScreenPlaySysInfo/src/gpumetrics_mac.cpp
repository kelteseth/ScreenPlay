// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/gpumetrics.h"

#include <algorithm>
#include <cstring>

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>

namespace ScreenPlaySysInfo {

namespace {

    bool cfDictInt64(CFDictionaryRef dict, CFStringRef key, int64_t& out)
    {
        const void* value = CFDictionaryGetValue(dict, key);
        if (!value || CFGetTypeID(value) != CFNumberGetTypeID())
            return false;
        return CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &out);
    }

    // "model" is a CFString on Apple Silicon's AGXAccelerator and a
    // NUL-terminated CFData on the IOPCIDevice parent of a discrete GPU.
    std::string modelName(io_registry_entry_t entry)
    {
        CFTypeRef model = IORegistryEntrySearchCFProperty(entry, kIOServicePlane, CFSTR("model"), kCFAllocatorDefault,
            kIORegistryIterateRecursively | kIORegistryIterateParents);
        if (!model)
            return { };
        std::string out;
        if (CFGetTypeID(model) == CFStringGetTypeID()) {
            char buffer[256] = { };
            if (CFStringGetCString(static_cast<CFStringRef>(model), buffer, sizeof(buffer), kCFStringEncodingUTF8))
                out = buffer;
        } else if (CFGetTypeID(model) == CFDataGetTypeID()) {
            const auto data = static_cast<CFDataRef>(model);
            const auto* bytes = reinterpret_cast<const char*>(CFDataGetBytePtr(data));
            out.assign(bytes, strnlen(bytes, size_t(CFDataGetLength(data))));
        }
        CFRelease(model);
        return out;
    }

    uint64_t vramTotal(io_registry_entry_t entry)
    {
        CFTypeRef value = IORegistryEntrySearchCFProperty(entry, kIOServicePlane, CFSTR("VRAM,totalMB"), kCFAllocatorDefault,
            kIORegistryIterateRecursively | kIORegistryIterateParents);
        if (!value)
            return 0;
        int64_t megabytes = 0;
        if (CFGetTypeID(value) == CFNumberGetTypeID())
            CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &megabytes);
        CFRelease(value);
        return megabytes > 0 ? uint64_t(megabytes) * 1024 * 1024 : 0;
    }

} // namespace

struct GpuLoadReader::Impl { };

GpuLoadReader::GpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

GpuLoadReader::~GpuLoadReader() = default;

// Every IOAccelerator (AGXAccelerator on Apple Silicon, the AMD/Intel drivers
// on Intel Macs) publishes a "PerformanceStatistics" dictionary that Activity
// Monitor reads too. It needs no entitlement or root.
std::vector<GpuLoad> GpuLoadReader::read()
{
    std::vector<GpuLoad> out;

    io_iterator_t iterator = IO_OBJECT_NULL;
    // MACH_PORT_NULL selects the default main port on every macOS version,
    // without the kIOMasterPortDefault deprecation.
    if (IOServiceGetMatchingServices(MACH_PORT_NULL, IOServiceMatching("IOAccelerator"), &iterator) != KERN_SUCCESS)
        return out;

    for (io_registry_entry_t entry = IOIteratorNext(iterator); entry != IO_OBJECT_NULL; entry = IOIteratorNext(iterator)) {
        GpuLoad load;
        load.name = modelName(entry);
        load.memoryTotal = vramTotal(entry);

        CFTypeRef stats = IORegistryEntryCreateCFProperty(entry, CFSTR("PerformanceStatistics"), kCFAllocatorDefault, 0);
        if (stats && CFGetTypeID(stats) == CFDictionaryGetTypeID()) {
            const auto dict = static_cast<CFDictionaryRef>(stats);
            int64_t value = 0;
            if (cfDictInt64(dict, CFSTR("Device Utilization %"), value)) {
                load.hasUsage = true;
                load.usage = std::clamp(float(value), 0.0f, 100.0f);
            }
            if (cfDictInt64(dict, CFSTR("vramUsedBytes"), value) && value > 0)
                load.memoryUsed = uint64_t(value);
            else if (cfDictInt64(dict, CFSTR("In use system memory"), value) && value > 0)
                load.memoryUsed = uint64_t(value);
        }
        if (stats)
            CFRelease(stats);
        IOObjectRelease(entry);

        out.push_back(std::move(load));
    }
    IOObjectRelease(iterator);
    return out;
}

} // namespace ScreenPlaySysInfo
