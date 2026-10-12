// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "wifi.h"

#include <QtConcurrent>

using namespace ScreenPlaySysInfo;

Wifi::Wifi(QObject* parent)
    : QObject(parent)
{
    connect(&m_pollWatcher, &QFutureWatcher<WifiBackend::Snapshot>::finished, this, [this]() {
        apply(m_pollWatcher.result());
    });
    connect(&m_pollTimer, &QTimer::timeout, this, &Wifi::poll);
    m_pollTimer.start(m_tickRate);
    poll();
}

Wifi::~Wifi()
{
    m_pollWatcher.disconnect(this);
    m_pollWatcher.waitForFinished();
}

void Wifi::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    m_tickRate = tickRate;
    m_pollTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

void Wifi::poll()
{
    if (m_pollWatcher.isRunning())
        return;
    m_pollWatcher.setFuture(QtConcurrent::run(&WifiBackend::read));
}

void Wifi::apply(const WifiBackend::Snapshot& snapshot)
{
    if (snapshot.hasAdapter == m_snapshot.hasAdapter && snapshot.connected == m_snapshot.connected
        && snapshot.interfaceName == m_snapshot.interfaceName && snapshot.ssid == m_snapshot.ssid
        && snapshot.ssidRestricted == m_snapshot.ssidRestricted && snapshot.signalPercent == m_snapshot.signalPercent
        && snapshot.rssiDbm == m_snapshot.rssiDbm)
        return;
    m_snapshot = snapshot;
    emit changed();
}

#include "moc_wifi.cpp"
