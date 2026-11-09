// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

#include "wifibackend.h"

// Wi-Fi connection state: network name and signal strength of the first
// wireless adapter. available is false on machines without one.
class Wifi : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed FINAL)
    Q_PROPERTY(bool connected READ connected NOTIFY changed FINAL)
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY changed FINAL)
    Q_PROPERTY(QString ssid READ ssid NOTIFY changed FINAL)
    Q_PROPERTY(bool ssidRestricted READ ssidRestricted NOTIFY changed FINAL)
    Q_PROPERTY(int signalPercent READ signalPercent NOTIFY changed FINAL)
    Q_PROPERTY(int rssi READ rssi NOTIFY changed FINAL)
    Q_PROPERTY(int tickRate READ tickRate WRITE setTickRate NOTIFY tickRateChanged FINAL)
    QML_NAMED_ELEMENT(WiFi)
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    explicit Wifi(QObject* parent = nullptr);
    ~Wifi() override;

    bool available() const { return m_snapshot.hasAdapter; }
    bool connected() const { return m_snapshot.connected; }
    QString interfaceName() const { return m_snapshot.interfaceName; }
    QString ssid() const { return m_snapshot.ssid; }
    bool ssidRestricted() const { return m_snapshot.ssidRestricted; }
    int signalPercent() const { return m_snapshot.signalPercent; }
    int rssi() const { return m_snapshot.rssiDbm; }
    int tickRate() const { return m_tickRate; }

    void setTickRate(int tickRate);

signals:
    void changed();
    void tickRateChanged(int tickRate);

private:
    void poll();
    void apply(const ScreenPlaySysInfo::WifiBackend::Snapshot& snapshot);

private:
    ScreenPlaySysInfo::WifiBackend::Snapshot m_snapshot;
    int m_tickRate = 5000;
    QTimer m_pollTimer;
    QFutureWatcher<ScreenPlaySysInfo::WifiBackend::Snapshot> m_pollWatcher;
};
