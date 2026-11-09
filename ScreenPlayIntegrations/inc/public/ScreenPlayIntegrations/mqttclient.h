// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

// An MQTT 3.1.1 client on top of Eclipse Paho's asynchronous C library. Paho
// calls back on its own threads; every callback is handed to this object's
// thread, so signals arrive like those of any other QObject.
//
// It reconnects on its own after a lost or failed connection, unless the
// broker refused the login, and subscribes again to every topic subscribed
// before.
class MqttClient : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    enum class State {
        Disconnected,
        Connecting,
        Connected,
    };
    Q_ENUM(State)

    enum class Error {
        // The broker refused the username or password. Not retried.
        NotAuthorized,
        // Could not connect, or the connection dropped. Retried.
        ConnectionFailed,
    };
    Q_ENUM(Error)

    struct Options {
        QString host;
        quint16 port = 1883;
        bool tls = false;
        // Off for devices that only have a self-signed certificate.
        bool verifyPeer = true;
        QString username;
        QString password;
        int keepAliveSeconds = 30;
    };

    explicit MqttClient(QObject* parent = nullptr);
    ~MqttClient() override;

    State state() const { return m_state; }

    void connectToBroker(const Options& options);
    void disconnectFromBroker();
    void subscribe(const QString& topic);
    void publish(const QString& topic, const QByteArray& payload);

signals:
    void stateChanged(MqttClient::State state);
    void connected();
    void errorOccurred(MqttClient::Error error, const QString& errorString);
    void messageReceived(const QString& topic, const QByteArray& payload);

private:
    friend struct MqttClientCallbacks;

    void connectHandle();
    void destroyHandle();
    void onConnected(quintptr context);
    void onConnectFailed(quintptr context, int code, const QString& message);
    void onConnectionLost(quintptr context, const QString& cause);
    void onMessage(quintptr context, const QString& topic, const QByteArray& payload);
    void sendSubscribe(const QString& topic);
    void scheduleReconnect();
    void setState(State state);

private:
    void* m_handle = nullptr;
    // Identifies the current Paho handle in its callbacks, so a callback of a
    // handle that was replaced or destroyed meanwhile is dropped.
    quintptr m_context = 0;
    Options m_options;
    // Paho reads these while the connect is in flight.
    QByteArray m_username;
    QByteArray m_password;
    QStringList m_topics;
    State m_state = State::Disconnected;
    QTimer m_reconnectTimer;
    int m_reconnectDelay = 0;
};
