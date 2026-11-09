// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTcpSocket>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "tr064client.h"

// A FRITZ!Box router on the local network: its internet connection and its
// calls. The box and the login come from an account in AccountStore
// (Settings ▸ Accounts in ScreenPlay).
//
// network is a flat map: online, externalIp, uptime (seconds),
// downstreamRate and upstreamRate (bytes per second right now),
// downstreamHistory and upstreamHistory (the last 20 rates, five seconds
// apart, oldest first), downstreamMax and upstreamMax (the line's bytes per
// second), activeDevices, wifiDevices and lanDevices. A value
// the box does not report is missing from the map. The FRITZ!Box counts
// traffic only for the whole line, never per device.
//
// calls is the box's call list, newest first, see FritzBoxApi::callList().
// activeCalls are the calls going on right now, from the call monitor:
// id, direction ("incoming" or "outgoing"), state ("ringing", "dialing" or
// "connected"), number, name and since (when it entered that state).
class FritzBox : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QString accountId READ accountId WRITE setAccountId NOTIFY accountIdChanged FINAL)
    // What to ask the box for; a widget that shows only calls leaves the
    // network alone.
    Q_PROPERTY(bool watchNetwork READ watchNetwork WRITE setWatchNetwork NOTIFY watchNetworkChanged FINAL)
    Q_PROPERTY(bool watchCalls READ watchCalls WRITE setWatchCalls NOTIFY watchCallsChanged FINAL)
    Q_PROPERTY(ConnectionState connectionState READ connectionState NOTIFY connectionStateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    Q_PROPERTY(QString boxName READ boxName NOTIFY boxChanged FINAL)
    Q_PROPERTY(QString boxModel READ boxModel NOTIFY boxChanged FINAL)
    Q_PROPERTY(QVariantMap network READ network NOTIFY networkChanged FINAL)
    Q_PROPERTY(QVariantList calls READ calls NOTIFY callsChanged FINAL)
    // Why the call list cannot be read, usually a missing permission of the
    // FRITZ!Box user.
    Q_PROPERTY(QString callsErrorString READ callsErrorString NOTIFY callsChanged FINAL)
    Q_PROPERTY(QVariantList activeCalls READ activeCalls NOTIFY activeCallsChanged FINAL)
    Q_PROPERTY(bool callMonitorConnected READ callMonitorConnected NOTIFY callMonitorConnectedChanged FINAL)
    // Every number in the box's phone books: name and number, by name.
    Q_PROPERTY(QVariantList contacts READ contacts NOTIFY contactsChanged FINAL)

public:
    enum class ConnectionState {
        // No account, or several and none picked in the widget's settings.
        NoAccount,
        // The box refused the login, or it could not be read.
        Disconnected,
        Connecting,
        Connected,
    };
    Q_ENUM(ConnectionState)

    explicit FritzBox(QObject* parent = nullptr);

    QString accountId() const { return m_accountId; }
    bool watchNetwork() const { return m_watchNetwork; }
    bool watchCalls() const { return m_watchCalls; }
    ConnectionState connectionState() const { return m_connectionState; }
    QString errorString() const { return m_errorString; }
    QString boxName() const { return m_boxName; }
    QString boxModel() const { return m_boxModel; }
    QVariantMap network() const { return m_network; }
    QVariantList calls() const { return m_calls; }
    QString callsErrorString() const { return m_callsErrorString; }
    QVariantList activeCalls() const { return m_activeCalls; }
    bool callMonitorConnected() const { return m_callMonitor.state() == QAbstractSocket::ConnectedState; }
    QVariantList contacts() const { return m_contactList; }

    Q_INVOKABLE QString contactName(const QString& number) const;

    void setAccountId(const QString& accountId);
    void setWatchNetwork(bool watch);
    void setWatchCalls(bool watch);

signals:
    void accountIdChanged();
    void watchNetworkChanged();
    void watchCallsChanged();
    void connectionStateChanged();
    void errorStringChanged();
    void boxChanged();
    void networkChanged();
    void callsChanged();
    void activeCallsChanged();
    void callMonitorConnectedChanged();
    void contactsChanged();

private:
    void useAccount();
    void verify();
    void startWatching();
    void stopWatching();
    void pollRates();
    void pollLine();
    void pollConnection(bool ppp);
    void pollDevices();
    void loadCalls();
    void loadPhonebooks();
    void connectCallMonitor();
    void onCallMonitorLine(const QString& line);
    QVariantList withContactNames(QVariantList calls) const;
    bool handleError(const Tr064Client::Error& error);
    void updateNetwork(const QVariantMap& values);
    void setActiveCalls(const QVariantList& calls);
    void setConnectionState(ConnectionState state);
    void setErrorString(const QString& errorString);
    void clearData();

private:
    Tr064Client m_tr064;
    QTcpSocket m_callMonitor;
    QTimer m_rateTimer;
    QTimer m_lineTimer;
    QTimer m_callListTimer;
    QTimer m_callListDelay;
    QTimer m_retryTimer;
    QTimer m_callMonitorRetry;
    ConnectionState m_connectionState = ConnectionState::NoAccount;
    bool m_watchNetwork = true;
    bool m_watchCalls = true;
    bool m_ratesPending = false;
    QString m_accountId;
    QString m_resolvedAccount;
    QString m_host;
    QString m_errorString;
    QString m_boxName;
    QString m_boxModel;
    QVariantMap m_network;
    QVariantList m_calls;
    QString m_callsErrorString;
    QVariantList m_activeCalls;
    QHash<QString, QString> m_contacts;
    QVariantList m_contactList;
};
