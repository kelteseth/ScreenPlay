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
    qint64 ticks = ScreenPlaySysInfo::readUptimeSeconds();
    if (ticks < 0)
        return;

    const auto seconds = ticks % 60;
    ticks /= 60;
    const auto minutes = ticks % 60;
    ticks /= 60;
    const auto hours = ticks;
    ticks /= 24;
    const auto days = ticks;
    ticks /= 365;
    const auto years = ticks;

    setSeconds(int(seconds));
    setMinutes(int(minutes));
    setHours(int(hours));
    setDays(int(days));
    setYears(int(years));
}

#include "moc_uptime.cpp"
