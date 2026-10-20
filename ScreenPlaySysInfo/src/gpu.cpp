// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "gpu.h"

#include "ScreenPlaySysInfo/gpumetrics.h"
#include "infoware/gpu.hpp"
#include "infoware/version.hpp"
#include <QDebug>
#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(sysInfoGpu, "screenplay.sysinfo.gpu")

static const char* vendor_name(iware::gpu::vendor_t vendor) noexcept
{
    switch (vendor) {
    case iware::gpu::vendor_t::intel:
        return "Intel";
    case iware::gpu::vendor_t::amd:
        return "AMD";
    case iware::gpu::vendor_t::nvidia:
        return "NVidia";
    case iware::gpu::vendor_t::microsoft:
        return "Microsoft";
    case iware::gpu::vendor_t::qualcomm:
        return "Qualcomm";
    case iware::gpu::vendor_t::apple:
        return "Apple";
    default:
        return "Unknown";
    }
}

/*!
    \class GPU
    \inmodule ScreenPlaySysInfo
    \brief  .
*/

/*!
 * \brief GPU::GPU
 */
GPU::GPU(QObject* parent)
    : QObject(parent)
    , m_loadReader(std::make_unique<ScreenPlaySysInfo::GpuLoadReader>())
{
    connect(&m_updateTimer, &QTimer::timeout, this, &GPU::update);
    m_updateTimer.start(m_tickRate);
    // Prime the delta counters so the first tick already reports real usage.
    m_loadReader->read();

    const auto device_properties = iware::gpu::device_properties();
    if (device_properties.empty()) {
        qCWarning(sysInfoGpu) << "No detection methods enabled";
        return;
    }

    // With an integrated and a discrete GPU, the one with the most memory is
    // the one worth naming.
    const iware::gpu::device_properties_t* primary = nullptr;
    for (const auto& properties_of_device : device_properties) {
        // Skip Windows default
        if (properties_of_device.name == "Basic Render Driver")
            continue;
        if (!primary || properties_of_device.memory_size > primary->memory_size)
            primary = &properties_of_device;
    }
    if (!primary)
        return;

    setVendor(vendor_name(primary->vendor));
    setName(QString::fromStdString(primary->name));
    setRamSize(primary->memory_size);
    setCacheSize(primary->cache_size);
    setMaxFrequency(primary->max_frequency);
}

GPU::~GPU() = default;

/*!
    Samples every adapter. \c usage is the busiest one, so a game on the
    discrete GPU shows even while the integrated GPU drives the desktop.
*/
void GPU::update()
{
    const auto loads = m_loadReader->read();

    bool hasUsage = false;
    float usage = 0.0f;
    QVariantList gpus;
    gpus.reserve(qsizetype(loads.size()));
    for (const auto& load : loads) {
        if (load.hasUsage) {
            hasUsage = true;
            usage = std::max(usage, load.usage);
        }
        gpus.append(QVariantMap {
            { "name", QString::fromStdString(load.name) },
            { "hasUsage", load.hasUsage },
            { "usage", load.usage },
            { "memoryUsed", double(load.memoryUsed) },
            { "memoryTotal", double(load.memoryTotal) },
        });
    }

    if (hasUsage == m_hasUsage && qFuzzyCompare(usage, m_usage) && gpus == m_gpus)
        return;
    m_hasUsage = hasUsage;
    m_usage = usage;
    m_gpus = gpus;
    emit loadChanged();
}

void GPU::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    m_tickRate = tickRate;
    m_updateTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

#include "moc_gpu.cpp"
