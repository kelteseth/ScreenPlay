// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QWebSocket>

// Live entity states from a Home Assistant server over its WebSocket API.
// Logs in with a long-lived access token, which the user creates on their
// Home Assistant profile page. The server URL and token are shared by every
// widget process through QSettings.
//
// An area is listed as "area.<area_id>". Its state is "on" while any of its
// lights, switches, fans or input booleans is on, and toggle() switches all of
// them, like the toggle on a Home Assistant area card.
class HomeAssistant : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(ConnectionState connectionState READ connectionState NOTIFY connectionStateChanged FINAL)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverUrlChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    Q_PROPERTY(QStringList entities READ entities WRITE setEntities NOTIFY entitiesChanged FINAL)
    Q_PROPERTY(QVariantList states READ states NOTIFY statesChanged FINAL)
    Q_PROPERTY(QVariantList availableEntities READ availableEntities NOTIFY availableEntitiesChanged FINAL)

public:
    enum class ConnectionState {
        Disconnected,
        Connecting,
        Connected,
    };
    Q_ENUM(ConnectionState)

    explicit HomeAssistant(QObject* parent = nullptr);

    ConnectionState connectionState() const { return m_connectionState; }
    QString serverUrl() const { return m_serverUrl; }
    QString errorString() const { return m_errorString; }
    QStringList entities() const { return m_entities; }
    QVariantList states() const { return m_states; }
    QVariantList availableEntities() const { return m_availableEntities; }

    void setEntities(const QStringList& entities);

    Q_INVOKABLE void connectToServer(const QString& serverUrl, const QString& accessToken);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void callService(const QString& domain, const QString& service, const QString& entityId, const QVariantMap& data = { });
    Q_INVOKABLE void toggle(const QString& entityId);

signals:
    void connectionStateChanged();
    void serverUrlChanged();
    void errorStringChanged();
    void entitiesChanged();
    void statesChanged();
    void availableEntitiesChanged();
    void entityStateChanged(const QString& entityId, const QString& state, const QString& previousState);

private:
    void open();
    void reconnect();
    void onTextMessage(const QString& message);
    void onAuthenticated();
    void onResult(const QJsonObject& message);
    void onEntitiesEvent(const QJsonObject& event);
    void subscribe();
    QStringList subscribedEntities() const;
    void sendServiceCall(const QString& domain, const QString& service, const QStringList& entityIds, const QVariantMap& data);
    int send(QJsonObject message);
    void sendPing();
    void setConnectionState(ConnectionState state);
    void setErrorString(const QString& errorString);
    void rebuildStates();
    void rebuildAreas();
    void rebuildAvailableEntities();

private:
    QWebSocket m_socket;
    QTimer m_reconnectTimer;
    QTimer m_pingTimer;
    ConnectionState m_connectionState = ConnectionState::Disconnected;
    QString m_serverUrl;
    QString m_accessToken;
    QString m_errorString;
    QStringList m_entities;
    QVariantList m_states;
    QVariantList m_availableEntities;
    QHash<QString, QVariantMap> m_entityStates;
    QJsonArray m_allStates;
    QJsonArray m_areaRegistry;
    QJsonArray m_deviceRegistry;
    QJsonArray m_entityRegistry;
    QHash<QString, QString> m_areaNames;
    QHash<QString, QStringList> m_areaMembers;
    int m_nextId = 1;
    int m_getStatesId = 0;
    int m_areaRegistryId = 0;
    int m_deviceRegistryId = 0;
    int m_entityRegistryId = 0;
    int m_subscriptionId = 0;
    int m_pingId = 0;
    bool m_pongPending = false;
    bool m_closing = false;
    int m_reconnectDelay = 0;
};
