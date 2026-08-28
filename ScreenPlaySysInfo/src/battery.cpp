// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "battery.h"

#include "systemmetrics.h"

Battery::Battery(QObject* parent)
    : QObject(parent)
{
    connect(&m_updateTimer, &QTimer::timeout, this, &Battery::update);
    m_updateTimer.start(m_tickRate);
    update();
}

void Battery::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    m_tickRate = tickRate;
    m_updateTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

void Battery::update()
{
    const auto status = ScreenPlaySysInfo::readBatteryStatus();
    if (!status.valid)
        return;

    if (status.hasBattery == m_hasBattery && status.percent == m_percent
        && status.charging == m_charging && status.acConnected == m_acConnected
        && status.secondsLeft == m_secondsLeft)
        return;

    m_hasBattery = status.hasBattery;
    m_percent = status.percent;
    m_charging = status.charging;
    m_acConnected = status.acConnected;
    m_secondsLeft = status.secondsLeft;
    emit changed();
}

#include "moc_battery.cpp"
