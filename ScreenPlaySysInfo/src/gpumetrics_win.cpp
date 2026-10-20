// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/gpumetrics.h"

#include <algorithm>
#include <cwchar>
#include <map>
#include <string_view>
#include <utility>

#include <windows.h>

#include <dxgi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wrl/client.h>

namespace ScreenPlaySysInfo {

namespace {

    std::string toUtf8(const wchar_t* text)
    {
        const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (size <= 1)
            return { };
        std::string out(size_t(size - 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, out.data(), size, nullptr, nullptr);
        return out;
    }

    uint64_t luidKey(const LUID& luid)
    {
        return (uint64_t(uint32_t(luid.HighPart)) << 32) | luid.LowPart;
    }

    // PDH instance names embed the adapter as "luid_0x<high>_0x<low>", e.g.
    // "pid_1234_luid_0x00000000_0x0000D1A3_phys_0_eng_3_engtype_3D".
    bool parseLuid(std::wstring_view instance, uint64_t& key)
    {
        const auto at = instance.find(L"luid_0x");
        if (at == std::wstring_view::npos)
            return false;
        const wchar_t* cursor = instance.data() + at + 7;
        wchar_t* end = nullptr;
        const unsigned long high = std::wcstoul(cursor, &end, 16);
        if (!end || std::wcsncmp(end, L"_0x", 3) != 0)
            return false;
        const unsigned long low = std::wcstoul(end + 3, &end, 16);
        key = (uint64_t(high) << 32) | uint32_t(low);
        return true;
    }

    struct Adapter {
        uint64_t luid = 0;
        std::string name;
        uint64_t memoryTotal = 0;
    };

    struct Counter {
        PDH_HCOUNTER handle = nullptr;
        DWORD format = PDH_FMT_DOUBLE;
        std::vector<char> storage;

        // Calls `visit(instanceName, value)` for every instance with valid data.
        // Instances come and go with the processes using the GPU; a new one has
        // no rate yet and reports an invalid status for its first sample.
        template <typename Visit>
        void forEach(Visit&& visit)
        {
            if (!handle)
                return;
            DWORD bufferSize = 0;
            DWORD itemCount = 0;
            if (PdhGetFormattedCounterArrayW(handle, format, &bufferSize, &itemCount, nullptr) != PDH_MORE_DATA
                || bufferSize == 0)
                return;
            storage.resize(bufferSize);
            auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(storage.data());
            if (PdhGetFormattedCounterArrayW(handle, format, &bufferSize, &itemCount, items) != ERROR_SUCCESS)
                return;
            for (DWORD i = 0; i < itemCount; ++i) {
                const auto status = items[i].FmtValue.CStatus;
                if (status != PDH_CSTATUS_VALID_DATA && status != PDH_CSTATUS_NEW_DATA)
                    continue;
                visit(std::wstring_view(items[i].szName), items[i].FmtValue);
            }
        }
    };

} // namespace

struct GpuLoadReader::Impl {
    std::vector<Adapter> adapters;
    PDH_HQUERY query = nullptr;
    Counter engine;
    Counter dedicatedMemory;
    bool primed = false;

    Impl()
    {
        enumerateAdapters();

        // The "GPU Engine" counters are the ones Task Manager uses and are
        // vendor neutral (WDDM 2.x, Windows 10 1709+). English paths keep this
        // working regardless of the system's UI language.
        if (PdhOpenQuery(nullptr, 0, &query) != ERROR_SUCCESS) {
            query = nullptr;
            return;
        }
        if (PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &engine.handle) != ERROR_SUCCESS)
            engine.handle = nullptr;
        // NOCAP100: one engine can briefly read above 100 across a sample edge;
        // clamping happens after summing per engine instead.
        engine.format = PDH_FMT_DOUBLE | PDH_FMT_NOCAP100;
        if (PdhAddEnglishCounterW(query, L"\\GPU Adapter Memory(*)\\Dedicated Usage", 0, &dedicatedMemory.handle) != ERROR_SUCCESS)
            dedicatedMemory.handle = nullptr;
        dedicatedMemory.format = PDH_FMT_LARGE;
    }

    ~Impl()
    {
        if (query)
            PdhCloseQuery(query);
    }

    void enumerateAdapters()
    {
        Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
            return;
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc { };
            if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
                continue;
            const uint64_t luid = luidKey(desc.AdapterLuid);
            // An adapter driving several outputs can be listed more than once.
            if (std::ranges::any_of(adapters, [luid](const Adapter& a) { return a.luid == luid; }))
                continue;
            adapters.push_back({ luid, toUtf8(desc.Description), uint64_t(desc.DedicatedVideoMemory) });
        }
    }

    std::vector<GpuLoad> read()
    {
        std::vector<GpuLoad> out;
        out.reserve(adapters.size());
        for (const auto& adapter : adapters)
            out.push_back({ .name = adapter.name, .memoryTotal = adapter.memoryTotal });

        if (!query || PdhCollectQueryData(query) != ERROR_SUCCESS)
            return out;
        if (!primed) {
            primed = true;
            return out;
        }

        auto indexOf = [this](uint64_t luid) -> int {
            const auto it = std::ranges::find(adapters, luid, &Adapter::luid);
            return it == adapters.end() ? -1 : int(it - adapters.begin());
        };

        // One instance per (process, engine). Sum the processes on each engine,
        // then the adapter is as busy as its busiest engine.
        std::map<std::wstring, double> perEngine;
        engine.forEach([&](std::wstring_view instance, const PDH_FMT_COUNTERVALUE& value) {
            const auto luidAt = instance.find(L"luid_");
            const auto typeAt = instance.find(L"_engtype_");
            if (luidAt == std::wstring_view::npos || typeAt == std::wstring_view::npos || typeAt < luidAt)
                return;
            perEngine[std::wstring(instance.substr(luidAt, typeAt - luidAt))] += value.doubleValue;
        });
        for (const auto& [engineKey, busy] : perEngine) {
            uint64_t luid = 0;
            if (!parseLuid(engineKey, luid))
                continue;
            const int index = indexOf(luid);
            if (index < 0)
                continue;
            auto& load = out[size_t(index)];
            load.usage = std::max(load.usage, std::clamp(float(busy), 0.0f, 100.0f));
        }
        // An idle adapter has no engine instances at all, which still means 0 %.
        for (auto& load : out)
            load.hasUsage = engine.handle != nullptr;

        dedicatedMemory.forEach([&](std::wstring_view instance, const PDH_FMT_COUNTERVALUE& value) {
            uint64_t luid = 0;
            if (!parseLuid(instance, luid))
                return;
            const int index = indexOf(luid);
            if (index >= 0 && value.largeValue > 0)
                out[size_t(index)].memoryUsed += uint64_t(value.largeValue);
        });
        return out;
    }
};

GpuLoadReader::GpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

GpuLoadReader::~GpuLoadReader() = default;

std::vector<GpuLoad> GpuLoadReader::read()
{
    return d->read();
}

} // namespace ScreenPlaySysInfo
