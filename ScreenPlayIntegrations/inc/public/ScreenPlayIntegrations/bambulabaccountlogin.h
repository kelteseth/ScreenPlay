// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>

#include "mqttclient.h"

// Adds a Bambu Lab printer as an account. While discovering, it lists the
// printers that announce themselves on the local network. add() connects
// with the access code and stores the printer only once it sent a report.
class BambuLabAccountLogin : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY stateChanged FINAL)
    Q_PROPERTY(QVariantList discoveredPrinters READ discoveredPrinters NOTIFY discoveredPrintersChanged FINAL)
    // From startDiscovery() until the first printer shows up or the search
    // gives up. Printers found later are still added.
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged FINAL)

public:
    enum class State {
        Idle,
        Connecting,
        Failed,
    };
    Q_ENUM(State)

    explicit BambuLabAccountLogin(QObject* parent = nullptr);

    State state() const { return m_state; }
    QString errorString() const { return m_errorString; }
    QVariantList discoveredPrinters() const { return m_discoveredPrinters; }
    bool searching() const { return m_searchTimeout.isActive(); }

    Q_INVOKABLE void startDiscovery();
    Q_INVOKABLE void stopDiscovery();
    Q_INVOKABLE void add(const QString& host, const QString& serial, const QString& accessCode);
    Q_INVOKABLE void cancel();

signals:
    void stateChanged();
    void discoveredPrintersChanged();
    void searchingChanged();
    void accountAdded(const QString& accountId);

private:
    void onDatagrams();
    void onMessage(const QString& topic, const QByteArray& payload);
    void fail(const QString& errorString);
    void stopSearching();

private:
    MqttClient m_mqtt;
    QUdpSocket m_discovery;
    QTimer m_searchTimeout;
    QTimer m_timeout;
    State m_state = State::Idle;
    QString m_host;
    QString m_serial;
    QString m_accessCode;
    QString m_productName;
    QString m_errorString;
    QVariantList m_discoveredPrinters;
};
