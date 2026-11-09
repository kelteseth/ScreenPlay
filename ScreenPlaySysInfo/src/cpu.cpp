// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "cpu.h"

#include "ScreenPlaySysInfo/cpumetrics.h"

#include <QLoggingCategory>

Q_LOGGING_CATEGORY(sysInfoCpu, "screenplay.sysinfo.cpu")

/*!
    \class CPU
    \inmodule ScreenPlaySysInfo
    \brief  .
*/
CPU::CPU(QObject* parent)
    : QObject(parent)
    , m_loadReader(std::make_unique<ScreenPlaySysInfo::CpuLoadReader>())
{
    connect(&m_updateTimer, &QTimer::timeout, this, &CPU::update);
    m_updateTimer.start(m_tickRate);
    updateCPUInfo();

    // Prime the load counters so the first tick already reports a real delta.
    m_loadReader->read();
}

CPU::~CPU() = default;

/*!
 * \brief CPU::update
 */
void CPU::update()
{
    const auto load = m_loadReader->read();
    if (!load.valid)
        return;

    setUsage(load.totalUsage);

    QList<qreal> perCore;
    perCore.reserve(int(load.perCore.size()));
    for (const float value : load.perCore)
        perCore.append(qreal(value));

    if (perCore != m_perCoreUsage) {
        m_perCoreUsage = perCore;
        emit perCoreUsageChanged();
    }
}

void CPU::setUsage(float usage)
{
    if (qFuzzyCompare(m_usage, usage))
        return;
    m_usage = usage;
    emit usageChanged(m_usage);
}

void CPU::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    qCDebug(sysInfoCpu) << "Tick rate changed";
    m_tickRate = tickRate;
    m_updateTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

void CPU::refreshCPUInfo()
{
    updateCPUInfo();
}

void CPU::updateCPUInfo()
{
    const auto info = ScreenPlaySysInfo::readCpuInfo();
    if (!info.valid) {
        qCWarning(sysInfoCpu) << "Could not read CPU info on this platform";
        return;
    }

    m_name = QString::fromStdString(info.name);
    m_socketDesignation = QString::fromStdString(info.socketDesignation);
    m_numberOfCores = info.physicalCores;
    m_threadCount = info.logicalCores;
    m_maxClockSpeed = info.maxClockSpeedMhz;
    m_l2CacheSize = info.l2CacheSize;
    m_l3CacheSize = info.l3CacheSize;

    qCDebug(sysInfoCpu) << "CPU info -" << m_name
                        << "cores:" << m_numberOfCores
                        << "threads:" << m_threadCount
                        << "MHz:" << m_maxClockSpeed;

    emit cpuInfoChanged();
}

#include "moc_cpu.cpp"
