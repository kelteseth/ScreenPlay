// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QTimer>

// Exposes the system battery state for widgets/wallpapers. On desktops without
// a battery, hasBattery is false and the rest stay at their unknown defaults so
// QML can simply hide the widget.
class Battery : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY changed)
    Q_PROPERTY(int percent READ percent NOTIFY changed)
    Q_PROPERTY(bool charging READ charging NOTIFY changed)
    Q_PROPERTY(bool acConnected READ acConnected NOTIFY changed)
    Q_PROPERTY(int secondsLeft READ secondsLeft NOTIFY changed)
    Q_PROPERTY(int tickRate READ tickRate WRITE setTickRate NOTIFY tickRateChanged)
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    explicit Battery(QObject* parent = nullptr);

    bool hasBattery() const { return m_hasBattery; }
    int percent() const { return m_percent; }
    bool charging() const { return m_charging; }
    bool acConnected() const { return m_acConnected; }
    int secondsLeft() const { return m_secondsLeft; }
    int tickRate() const { return m_tickRate; }

    void setTickRate(int tickRate);

signals:
    void changed();
    void tickRateChanged(int tickRate);

public slots:
    void update();

private:
    bool m_hasBattery = false;
    int m_percent = -1;
    bool m_charging = false;
    bool m_acConnected = false;
    int m_secondsLeft = -1;
    int m_tickRate = 2000;
    QTimer m_updateTimer;
};
