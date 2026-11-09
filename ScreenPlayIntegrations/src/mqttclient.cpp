// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "mqttclient.h"

#include <QHash>
#include <QLoggingCategory>
#include <QMutex>
#include <QMutexLocker>
#include <QPointer>
#include <QUuid>

#include <MQTTAsync.h>

#include <atomic>

Q_LOGGING_CATEGORY(integrationsMqtt, "screenplay.integrations.mqtt")

namespace {
constexpr int maxReconnectDelay = 60000;
// CONNACK return codes for a refused login.
constexpr int connackBadCredentials = 4;
constexpr int connackNotAuthorized = 5;

// Paho calls back on its own threads, possibly while the client is being
// destroyed. The callbacks therefore get a number instead of a pointer and look
// the client up here, under a lock its destructor takes too.
QMutex s_clientsMutex;
QHash<quintptr, MqttClient*> s_clients;
std::atomic<quintptr> s_nextContext { 1 };

void* toPaho(quintptr context)
{
    return reinterpret_cast<void*>(context);
}

quintptr fromPaho(void* context)
{
    return reinterpret_cast<quintptr>(context);
}
}

struct MqttClientCallbacks {
    template <typename Function>
    static void post(void* pahoContext, Function function)
    {
        const quintptr context = fromPaho(pahoContext);
        QMutexLocker lock(&s_clientsMutex);
        MqttClient* client = s_clients.value(context);
        if (!client)
            return;
        QMetaObject::invokeMethod(client, [client, context, function = std::move(function)]() { function(client, context); }, Qt::QueuedConnection);
    }

    static void connected(void* context, MQTTAsync_successData*)
    {
        post(context, [](MqttClient* client, quintptr context) { client->onConnected(context); });
    }

    static void connectFailed(void* context, MQTTAsync_failureData* response)
    {
        const int code = response ? response->code : MQTTASYNC_FAILURE;
        const QString message = response && response->message ? QString::fromUtf8(response->message) : QString();
        post(context, [code, message](MqttClient* client, quintptr context) { client->onConnectFailed(context, code, message); });
    }

    static void connectionLost(void* context, char* cause)
    {
        const QString text = cause ? QString::fromUtf8(cause) : QString();
        post(context, [text](MqttClient* client, quintptr context) { client->onConnectionLost(context, text); });
    }

    static int messageArrived(void* context, char* topicName, int topicLen, MQTTAsync_message* message)
    {
        const QString topic = topicLen > 0 ? QString::fromUtf8(topicName, topicLen) : QString::fromUtf8(topicName);
        const QByteArray payload(static_cast<const char*>(message->payload), message->payloadlen);
        MQTTAsync_freeMessage(&message);
        MQTTAsync_free(topicName);
        post(context, [topic, payload](MqttClient* client, quintptr context) { client->onMessage(context, topic, payload); });
        return 1;
    }
};

MqttClient::MqttClient(QObject* parent)
    : QObject(parent)
{
    m_reconnectTimer.setSingleShot(true);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &MqttClient::connectHandle);
}

MqttClient::~MqttClient()
{
    destroyHandle();
}

void MqttClient::connectToBroker(const Options& options)
{
    destroyHandle();
    m_options = options;
    m_username = options.username.toUtf8();
    m_password = options.password.toUtf8();
    m_reconnectDelay = 0;

    const QString uri = QString("%1://%2:%3").arg(options.tls ? "ssl" : "tcp", options.host).arg(options.port);
    const QByteArray clientId = "screenplay-" + QUuid::createUuid().toByteArray(QUuid::Id128).left(12);
    MQTTAsync_createOptions createOptions = MQTTAsync_createOptions_initializer;
    createOptions.MQTTVersion = MQTTVERSION_3_1_1;
    MQTTAsync handle = nullptr;
    const int created = MQTTAsync_createWithOptions(&handle, uri.toUtf8().constData(), clientId.constData(), MQTTCLIENT_PERSISTENCE_NONE, nullptr, &createOptions);
    if (created != MQTTASYNC_SUCCESS) {
        qCWarning(integrationsMqtt) << "Could not create a client for" << uri << MQTTAsync_strerror(created);
        emit errorOccurred(Error::ConnectionFailed, QString::fromUtf8(MQTTAsync_strerror(created)));
        return;
    }
    m_handle = handle;
    m_context = s_nextContext++;
    {
        QMutexLocker lock(&s_clientsMutex);
        s_clients.insert(m_context, this);
    }
    MQTTAsync_setCallbacks(m_handle, toPaho(m_context), &MqttClientCallbacks::connectionLost, &MqttClientCallbacks::messageArrived, nullptr);
    connectHandle();
}

void MqttClient::disconnectFromBroker()
{
    destroyHandle();
    m_topics.clear();
}

void MqttClient::subscribe(const QString& topic)
{
    if (m_topics.contains(topic))
        return;
    m_topics.append(topic);
    if (m_state == State::Connected)
        sendSubscribe(topic);
}

void MqttClient::publish(const QString& topic, const QByteArray& payload)
{
    if (m_state != State::Connected) {
        qCWarning(integrationsMqtt) << "Not connected, dropping a message to" << topic;
        return;
    }
    const int rc = MQTTAsync_send(m_handle, topic.toUtf8().constData(), static_cast<int>(payload.size()), payload.constData(), 0, 0, nullptr);
    if (rc != MQTTASYNC_SUCCESS)
        qCWarning(integrationsMqtt) << "Could not publish to" << topic << MQTTAsync_strerror(rc);
}

void MqttClient::connectHandle()
{
    if (!m_handle)
        return;
    MQTTAsync_connectOptions options = MQTTAsync_connectOptions_initializer;
    options.MQTTVersion = MQTTVERSION_3_1_1;
    options.keepAliveInterval = m_options.keepAliveSeconds;
    options.cleansession = 1;
    options.connectTimeout = 10;
    options.username = m_username.isEmpty() ? nullptr : m_username.constData();
    options.password = m_password.isEmpty() ? nullptr : m_password.constData();
    options.onSuccess = &MqttClientCallbacks::connected;
    options.onFailure = &MqttClientCallbacks::connectFailed;
    options.context = toPaho(m_context);
    MQTTAsync_SSLOptions ssl = MQTTAsync_SSLOptions_initializer;
    if (m_options.tls) {
        ssl.enableServerCertAuth = m_options.verifyPeer ? 1 : 0;
        ssl.verify = m_options.verifyPeer ? 1 : 0;
        options.ssl = &ssl;
    }
    setState(State::Connecting);
    const int rc = MQTTAsync_connect(m_handle, &options);
    if (rc != MQTTASYNC_SUCCESS) {
        qCWarning(integrationsMqtt) << "Could not connect to" << m_options.host << MQTTAsync_strerror(rc);
        onConnectFailed(m_context, rc, QString::fromUtf8(MQTTAsync_strerror(rc)));
    }
}

void MqttClient::destroyHandle()
{
    m_reconnectTimer.stop();
    if (m_handle) {
        {
            QMutexLocker lock(&s_clientsMutex);
            s_clients.remove(m_context);
        }
        MQTTAsync handle = m_handle;
        MQTTAsync_destroy(&handle);
        m_handle = nullptr;
        m_context = 0;
    }
    setState(State::Disconnected);
}

void MqttClient::onConnected(quintptr context)
{
    if (context != m_context)
        return;
    m_reconnectDelay = 0;
    setState(State::Connected);
    for (const QString& topic : std::as_const(m_topics))
        sendSubscribe(topic);
    emit connected();
}

void MqttClient::onConnectFailed(quintptr context, int code, const QString& message)
{
    if (context != m_context)
        return;
    if (code == connackBadCredentials || code == connackNotAuthorized) {
        qCWarning(integrationsMqtt) << m_options.host << "refused the login, code" << code;
        setState(State::Disconnected);
        emit errorOccurred(Error::NotAuthorized, message);
        return;
    }
    qCWarning(integrationsMqtt) << "Could not connect to" << m_options.host << code << message;
    setState(State::Connecting);
    emit errorOccurred(Error::ConnectionFailed, message);
    scheduleReconnect();
}

void MqttClient::onConnectionLost(quintptr context, const QString& cause)
{
    if (context != m_context)
        return;
    qCWarning(integrationsMqtt) << "Lost the connection to" << m_options.host << cause;
    setState(State::Connecting);
    emit errorOccurred(Error::ConnectionFailed, cause);
    scheduleReconnect();
}

void MqttClient::onMessage(quintptr context, const QString& topic, const QByteArray& payload)
{
    if (context == m_context)
        emit messageReceived(topic, payload);
}

void MqttClient::sendSubscribe(const QString& topic)
{
    const int rc = MQTTAsync_subscribe(m_handle, topic.toUtf8().constData(), 0, nullptr);
    if (rc != MQTTASYNC_SUCCESS)
        qCWarning(integrationsMqtt) << "Could not subscribe to" << topic << MQTTAsync_strerror(rc);
}

void MqttClient::scheduleReconnect()
{
    if (m_reconnectTimer.isActive())
        return;
    m_reconnectDelay = m_reconnectDelay == 0 ? 2000 : std::min(m_reconnectDelay * 2, maxReconnectDelay);
    m_reconnectTimer.start(m_reconnectDelay);
}

void MqttClient::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(state);
}

#include "moc_mqttclient.cpp"
