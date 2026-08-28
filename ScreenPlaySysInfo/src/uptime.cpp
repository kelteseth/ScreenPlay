// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "uptime.h"

#include "systemmetrics.h"

/*!
    \class Uptime
    \inmodule ScreenPlaySysInfo
    \brief  .
*/
Uptime::Uptime(QObject* parent)
    : QObject(parent)
{
    QObject::connect(&m_updateTimer, &QTimer::timeout, this, &Uptime::update);
    m_updateTimer.start(m_tickRate);
    update();
}

/*!
 * \brief Uptime::update
 */
void Uptime::update()
{
    const qint64 total = ScreenPlaySysInfo::readUptimeSeconds();
    if (total < 0)
        return;

    // Each value is the remainder within the next larger unit, so QML can print
    // them together as one "3 days 4 hours 12 minutes" breakdown. Years are
    // approximated as 365 days.
    setSeconds(int(total % 60));
    setMinutes(int((total / 60) % 60));
    setHours(int((total / 3600) % 24));
    setDays(int((total / 86400) % 365));
    setYears(int(total / (86400 * 365)));
}

#include "moc_uptime.cpp"
