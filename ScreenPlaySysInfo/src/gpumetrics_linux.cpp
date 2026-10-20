// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/gpumetrics.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <string_view>

#include <dlfcn.h>

namespace ScreenPlaySysInfo {

namespace {

    namespace fs = std::filesystem;

    std::string readFirstLine(const fs::path& path)
    {
        std::ifstream file(path);
        std::string line;
        if (file)
            std::getline(file, line);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        return line;
    }

    bool readUInt64(const fs::path& path, uint64_t& out)
    {
        const std::string text = readFirstLine(path);
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
        return error == std::errc() && end != text.data();
    }

    std::string vendorLabel(std::string_view pciVendor)
    {
        if (pciVendor == "0x1002")
            return "AMD";
        if (pciVendor == "0x8086")
            return "Intel";
        if (pciVendor == "0x10de")
            return "NVIDIA";
        return "GPU";
    }

    // Just the handful of NVML entry points we call, loaded at runtime so the
    // build needs no CUDA toolkit and machines without the NVIDIA driver work.
    struct Nvml {
        using Device = struct nvmlDevice_st*;
        struct Utilization {
            unsigned int gpu;
            unsigned int memory;
        };
        struct Memory {
            unsigned long long total;
            unsigned long long free;
            unsigned long long used;
        };

        void* library = nullptr;
        int (*init)() = nullptr;
        int (*shutdown)() = nullptr;
        int (*deviceCount)(unsigned int*) = nullptr;
        int (*deviceByIndex)(unsigned int, Device*) = nullptr;
        int (*deviceName)(Device, char*, unsigned int) = nullptr;
        int (*utilization)(Device, Utilization*) = nullptr;
        int (*memoryInfo)(Device, Memory*) = nullptr;
        bool ready = false;

        Nvml()
        {
            library = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
            if (!library)
                return;
            init = reinterpret_cast<decltype(init)>(dlsym(library, "nvmlInit_v2"));
            shutdown = reinterpret_cast<decltype(shutdown)>(dlsym(library, "nvmlShutdown"));
            deviceCount = reinterpret_cast<decltype(deviceCount)>(dlsym(library, "nvmlDeviceGetCount_v2"));
            deviceByIndex = reinterpret_cast<decltype(deviceByIndex)>(dlsym(library, "nvmlDeviceGetHandleByIndex_v2"));
            deviceName = reinterpret_cast<decltype(deviceName)>(dlsym(library, "nvmlDeviceGetName"));
            utilization = reinterpret_cast<decltype(utilization)>(dlsym(library, "nvmlDeviceGetUtilizationRates"));
            memoryInfo = reinterpret_cast<decltype(memoryInfo)>(dlsym(library, "nvmlDeviceGetMemoryInfo"));
            ready = init && shutdown && deviceCount && deviceByIndex && deviceName && utilization && memoryInfo && init() == 0;
        }

        ~Nvml()
        {
            if (ready)
                shutdown();
            if (library)
                dlclose(library);
        }

        void read(std::vector<GpuLoad>& out) const
        {
            unsigned int count = 0;
            if (!ready || deviceCount(&count) != 0)
                return;
            for (unsigned int i = 0; i < count; ++i) {
                Device device = nullptr;
                if (deviceByIndex(i, &device) != 0)
                    continue;
                GpuLoad load;
                char name[96] = { };
                if (deviceName(device, name, sizeof(name)) == 0)
                    load.name = name;
                Utilization rates { };
                if (utilization(device, &rates) == 0) {
                    load.hasUsage = true;
                    load.usage = std::clamp(float(rates.gpu), 0.0f, 100.0f);
                }
                Memory memory { };
                if (memoryInfo(device, &memory) == 0) {
                    load.memoryUsed = memory.used;
                    load.memoryTotal = memory.total;
                }
                out.push_back(std::move(load));
            }
        }
    };

} // namespace

struct GpuLoadReader::Impl {
    Nvml nvml;
};

GpuLoadReader::GpuLoadReader()
    : d(std::make_unique<Impl>())
{
}

GpuLoadReader::~GpuLoadReader() = default;

// Linux has no vendor-neutral busy counter. amdgpu publishes one in sysfs,
// NVIDIA only through NVML. i915/xe expose engine time solely via the perf PMU
// (needs CAP_PERFMON) or per-client fdinfo, so Intel GPUs report no usage.
std::vector<GpuLoad> GpuLoadReader::read()
{
    std::vector<GpuLoad> out;
    d->nvml.read(out);

    std::error_code error;
    for (const auto& card : fs::directory_iterator("/sys/class/drm", error)) {
        const std::string cardName = card.path().filename().string();
        // Connector entries like "card0-DP-1" share the prefix.
        if (!cardName.starts_with("card") || cardName.find('-') != std::string::npos)
            continue;
        const fs::path device = card.path() / "device";
        std::error_code linkError;
        const std::string driver = fs::read_symlink(device / "driver", linkError).filename().string();
        if (linkError || (driver == "nvidia" && d->nvml.ready))
            continue;

        GpuLoad load;
        load.name = readFirstLine(device / "product_name");
        if (load.name.empty())
            load.name = vendorLabel(readFirstLine(device / "vendor")) + " " + readFirstLine(device / "device");

        uint64_t value = 0;
        if (readUInt64(device / "gpu_busy_percent", value)) {
            load.hasUsage = true;
            load.usage = std::clamp(float(value), 0.0f, 100.0f);
        }
        if (readUInt64(device / "mem_info_vram_used", value))
            load.memoryUsed = value;
        if (readUInt64(device / "mem_info_vram_total", value))
            load.memoryTotal = value;
        out.push_back(std::move(load));
    }
    return out;
}

} // namespace ScreenPlaySysInfo
