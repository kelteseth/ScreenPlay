// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantMap>

#include "mqttclient.h"

// The live status of a Bambu Lab printer on the local network, over its own
// MQTT broker. The printer and its access code come from an account in
// AccountStore (Settings ▸ Accounts in ScreenPlay).
//
// status holds what the printer reported, as a flat map: state ("idle",
// "preparing", "printing", "paused", "finished", "failed" or "" before the
// first report), stage, jobName, progress, remainingMinutes, layer,
// totalLayers, nozzleTemperature, nozzleTarget, bedTemperature, bedTarget,
// chamberTemperature, fanSpeed, lightOn, errorCode, alerts and trays. A number
// the printer does not report is missing from the map.
class BambuLab : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QString accountId READ accountId WRITE setAccountId NOTIFY accountIdChanged FINAL)
    Q_PROPERTY(ConnectionState connectionState READ connectionState NOTIFY connectionStateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    Q_PROPERTY(QString printerName READ printerName NOTIFY printerChanged FINAL)
    Q_PROPERTY(QString printerModel READ printerModel NOTIFY printerChanged FINAL)
    Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged FINAL)

public:
    enum class ConnectionState {
        // No account, or several and none picked in the widget's settings.
        NoAccount,
        // The printer refused the access code, or it could not be read.
        Disconnected,
        Connecting,
        Connected,
    };
    Q_ENUM(ConnectionState)

    explicit BambuLab(QObject* parent = nullptr);

    QString accountId() const { return m_accountId; }
    ConnectionState connectionState() const { return m_connectionState; }
    QString errorString() const { return m_errorString; }
    QString printerName() const { return m_printerName; }
    QString printerModel() const { return m_printerModel; }
    QVariantMap status() const { return m_status; }

    void setAccountId(const QString& accountId);

signals:
    void accountIdChanged();
    void connectionStateChanged();
    void errorStringChanged();
    void printerChanged();
    void statusChanged();

private:
    void useAccount();
    void onMessage(const QString& topic, const QByteArray& payload);
    void onError(MqttClient::Error error, const QString& errorString);
    void setConnectionState(ConnectionState state);
    void setErrorString(const QString& errorString);
    void clearStatus();

private:
    MqttClient m_mqtt;
    ConnectionState m_connectionState = ConnectionState::NoAccount;
    QString m_accountId;
    QString m_resolvedAccount;
    QString m_host;
    QString m_serial;
    QString m_errorString;
    QString m_printerName;
    QString m_printerModel;
    QJsonObject m_report;
    QVariantMap m_status;
};
