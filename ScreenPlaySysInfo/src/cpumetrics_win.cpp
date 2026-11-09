// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/cpumetrics.h"

#include <algorithm>
#include <cstdlib>
#include <cwchar>

#include <windows.h>

#include <pdh.h>
#include <pdhmsg.h>

namespace ScreenPlaySysInfo {

namespace {

    std::string toUtf8(const wchar_t* text)
    {
        if (!text)
            return { };
        const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (size <= 1)
            return { };
        std::string out(size_t(size - 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
        return out;
    }

    // The processor name and nominal clock live in the registry; reading them
    // directly avoids the WMI/COM round trip this used to need.
    std::string registryString(const wchar_t* subKey, const wchar_t* value)
    {
        wchar_t buffer[512] = { };
        DWORD size = sizeof(buffer);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, subKey, value, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS)
            return { };
        return toUtf8(buffer);
    }

    DWORD registryDword(const wchar_t* subKey, const wchar_t* value)
    {
        DWORD result = 0;
        DWORD size = sizeof(result);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, subKey, value, RRF_RT_REG_DWORD, nullptr, &result, &size) != ERROR_SUCCESS)
            return 0;
        return result;
    }

    uint64_t fileTimeToUInt64(const FILETIME& fileTime)
    {
        ULARGE_INTEGER value;
        value.LowPart = fileTime.dwLowDateTime;
        value.HighPart = fileTime.dwHighDateTime;
        return value.QuadPart;
    }

} // namespace

CpuInfo readCpuInfo()
{
    CpuInfo out;

    const wchar_t* processorKey = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    out.name = registryString(processorKey, L"ProcessorNameString");
    out.maxClockSpeedMhz = int(registryDword(processorKey, L"~MHz"));

    // GetLogicalProcessorInformation gives both the core/thread split and the
    // cache sizes in one pass.
    DWORD length = 0;
    GetLogicalProcessorInformation(nullptr, &length);
    if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && length > 0) {
        std::vector<char> storage(length);
        auto* entries = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION*>(storage.data());
        if (GetLogicalProcessorInformation(entries, &length)) {
            const DWORD count = length / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);
            for (DWORD i = 0; i < count; ++i) {
                switch (entries[i].Relationship) {
                case RelationProcessorCore: {
                    ++out.physicalCores;
                    ULONG_PTR mask = entries[i].ProcessorMask;
                    while (mask) {
                        out.logicalCores += int(mask & 1);
                        mask >>= 1;
                    }
                    break;
                }
                case RelationCache: {
                    const auto& cache = entries[i].Cache;
                    if (cache.Level == 2 && out.l2CacheSize == 0)
                        out.l2CacheSize = int(cache.Size);
                    else if (cache.Level == 3 && out.l3CacheSize == 0)
                        out.l3CacheSize = int(cache.Size);
                    break;
                }
                default:
                    break;
                }
            }
        }
    }

    // socketDesignation stays empty: it was only ever available through the WMI
    // query this replaces, and nothing consumes it.
    out.valid = !out.name.empty() || out.logicalCores > 0;
    return out;
}

struct CpuLoadReader::Impl {
    uint64_t previousIdle = 0;
    uint64_t previousKernel = 0;
    uint64_t previousUser = 0;
    bool primed = false;

    PDH_HQUERY pdhQuery = nullptr;
    PDH_HCOUNTER pdhCounter = nullptr;
    bool pdhReady = false;

    Impl()
    {
        // The English counter path keeps this working regardless of the
        // system's UI language.
        if (PdhOpenQuery(nullptr, 0, &pdhQuery) == ERROR_SUCCESS) {
            if (PdhAddEnglishCounterW(pdhQuery, L"\\Processor(*)\\% Processor Time", 0, &pdhCounter) == ERROR_SUCCESS) {
                PdhCollectQueryData(pdhQuery); // prime the first sample
                pdhReady = true;
            }
        }
    }

    ~Impl()
    {
        if (pdhQuery)
            PdhCloseQuery(pdhQuery);
    }

    std::vector<float> perCore()
    {
        std::vector<float> usage;
        if (!pdhReady || PdhCollectQueryData(pdhQuery) != ERROR_SUCCESS)
            return usage;

        DWORD bufferSize = 0;
        DWORD itemCount = 0;
        if (PdhGetFormattedCounterArrayW(pdhCounter, PDH_FMT_DOUBLE, &bufferSize, &itemCount, nullptr) != PDH_MORE_DATA
            || bufferSize == 0)
            return usage;

        std::vector<char> storage(bufferSize);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(storage.data());
        if (PdhGetFormattedCounterArrayW(pdhCounter, PDH_FMT_DOUBLE, &bufferSize, &itemCount, items) != ERROR_SUCCESS)
            return usage;

        // The wildcard yields one instance per logical core named "0".."N" plus
        // a "_Total" aggregate. Keep the numeric cores, ordered by index.
        std::vector<std::pair<long, float>> cores;
        for (DWORD i = 0; i < itemCount; ++i) {
            wchar_t* end = nullptr;
            const long index = std::wcstol(items[i].szName, &end, 10);
            if (!end || *end != L'\0' || end == items[i].szName)
                continue; // "_Total" and friends
            cores.emplace_back(index, std::clamp(float(items[i].FmtValue.doubleValue), 0.0f, 100.0f));
        }
        std::sort(cores.begin(), cores.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

        usage.reserve(cores.size());
        for (const auto& core : cores)
            usage.push_back(core.second);
        return usage;
    }
};

CpuLoadReader::CpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

CpuLoadReader::~CpuLoadReader() = default;

CpuLoad CpuLoadReader::read()
{
    CpuLoad out;

    FILETIME idleTime, kernelTime, userTime;
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime))
        return out;

    const uint64_t idle = fileTimeToUInt64(idleTime);
    const uint64_t kernel = fileTimeToUInt64(kernelTime);
    const uint64_t user = fileTimeToUInt64(userTime);

    if (!d->primed) {
        d->previousIdle = idle;
        d->previousKernel = kernel;
        d->previousUser = user;
        d->primed = true;
        return out;
    }

    // kernelTime already includes idleTime, so the busy share is
    // (kernel + user - idle) / (kernel + user).
    const uint64_t idleDelta = idle - d->previousIdle;
    const uint64_t kernelDelta = kernel - d->previousKernel;
    const uint64_t userDelta = user - d->previousUser;

    d->previousIdle = idle;
    d->previousKernel = kernel;
    d->previousUser = user;

    const uint64_t totalDelta = kernelDelta + userDelta;
    if (totalDelta == 0)
        return out;

    out.valid = true;
    out.totalUsage = std::clamp(float(double(totalDelta - idleDelta) / double(totalDelta) * 100.0), 0.0f, 100.0f);
    out.perCore = d->perCore();
    return out;
}

} // namespace ScreenPlaySysInfo
