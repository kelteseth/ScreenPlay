// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "battery.h"

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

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
    bool hasBattery = m_hasBattery;
    int percent = m_percent;
    bool charging = m_charging;
    bool acConnected = m_acConnected;
    int secondsLeft = m_secondsLeft;

#ifdef Q_OS_WIN
    SYSTEM_POWER_STATUS status {};
    if (GetSystemPowerStatus(&status)) {
        // BatteryFlag bit 128 == "no system battery".
        hasBattery = !(status.BatteryFlag & 128) && status.BatteryLifePercent != 255;
        percent = status.BatteryLifePercent == 255 ? -1 : int(status.BatteryLifePercent);
        acConnected = status.ACLineStatus == 1;
        // Bit 8 of BatteryFlag == charging.
        charging = (status.BatteryFlag & 8) != 0;
        secondsLeft = status.BatteryLifeTime == DWORD(-1) ? -1 : int(status.BatteryLifeTime);
    }
#endif

    if (hasBattery == m_hasBattery && percent == m_percent && charging == m_charging
        && acConnected == m_acConnected && secondsLeft == m_secondsLeft)
        return;

    m_hasBattery = hasBattery;
    m_percent = percent;
    m_charging = charging;
    m_acConnected = acConnected;
    m_secondsLeft = secondsLeft;
    emit changed();
}

#include "moc_battery.cpp"
