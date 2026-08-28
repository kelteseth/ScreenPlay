// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ram.h"

#include "systemmetrics.h"

#include <QtQml/qqml.h>
#include <qmetatype.h>

/*!
    \class RAM
    \inmodule ScreenPlaySysInfo
    \brief  .

*/
RAM::RAM(QObject* parent)
    : QObject(parent)
{
    connect(&m_updateTimer, &QTimer::timeout, this, &RAM::update);
    m_updateTimer.start(m_tickRate);
}

/*!
 * \brief RAM::update
 */
void RAM::update()
{
    const auto status = ScreenPlaySysInfo::readMemoryStatus();
    if (!status.valid)
        return;

    setTotalPhysicalMemory(status.totalPhysical);
    setTotalPagingMemory(status.totalPaging);
    setTotalVirtualMemory(status.totalVirtual);

    setUsedPhysicalMemory(status.usedPhysical);
    setUsedPagingMemory(status.usedPaging);
    setUsedVirtualMemory(status.usedVirtual);

    setUsage(status.usagePercent);
}

#include "moc_ram.cpp"
