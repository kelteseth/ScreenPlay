// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "homeassistant.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QSettings>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsHomeAssistant, "screenplay.integrations.homeassistant")

namespace {
constexpr int pingInterval = 30000;
constexpr int settingsPollInterval = 5000;
constexpr int maxReconnectDelay = 60000;

QSettings connectionSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "ScreenPlay", "HomeAssistant");
}

// Accepts what users copy from the browser, "homeassistant.local:8123" or
// "https://example.ui.nabu.casa/lovelace/0", and turns it into the
// WebSocket endpoint.
QUrl websocketUrl(const QString& serverUrl)
{
    QString text = serverUrl.trimmed();
    if (!text.contains("://"))
        text.prepend("http://");
    QUrl url(text);
    if (url.scheme() == "https" || url.scheme() == "wss")
        url.setScheme("wss");
    else
        url.setScheme("ws");
    url.setPath("/api/websocket");
    url.setQuery(QString());
    url.setFragment(QString());
    return url;
}

QDateTime fromTimestamp(const QJsonValue& value)
{
    return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(value.toDouble() * 1000.0));
}
}

HomeAssistant::HomeAssistant(QObject* parent)
    : QObject(parent)
{
    m_reconnectTimer.setSingleShot(true);
    m_pingTimer.setInterval(pingInterval);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &HomeAssistant::open);
    connect(&m_pingTimer, &QTimer::timeout, this, &HomeAssistant::sendPing);
    connect(&m_socket, &QWebSocket::textMessageReceived, this, &HomeAssistant::onTextMessage);
    connect(&m_socket, &QWebSocket::disconnected, this, [this]() {
        m_pingTimer.stop();
        m_pongPending = false;
        m_subscriptionId = 0;
        m_getStatesId = 0;
        // connectToServer() aborts the old socket right before opening the new one.
        if (m_closing || m_socket.state() != QAbstractSocket::UnconnectedState)
            return;
        setConnectionState(ConnectionState::Connecting);
        reconnect();
    });
    connect(&m_socket, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        qCWarning(integrationsHomeAssistant) << error << m_socket.errorString();
        setErrorString(m_socket.errorString());
        if (!m_closing && m_socket.state() == QAbstractSocket::UnconnectedState)
            reconnect();
    });
    open();
}

void HomeAssistant::setEntities(const QStringList& entities)
{
    QStringList ids;
    for (const QString& entity : entities) {
        const QString id = entity.trimmed().toLower();
        if (!id.isEmpty() && !ids.contains(id))
            ids.append(id);
    }
    if (m_entities == ids)
        return;
    m_entities = ids;
    emit entitiesChanged();
    if (m_connectionState == ConnectionState::Connected)
        subscribe();
    else
        rebuildStates();
}

void HomeAssistant::connectToServer(const QString& serverUrl, const QString& accessToken)
{
    const QString url = serverUrl.trimmed();
    const QString token = accessToken.trimmed();
    if (url.isEmpty() || websocketUrl(url).host().isEmpty()) {
        setErrorString("Enter the address of your Home Assistant server");
        return;
    }
    if (token.isEmpty()) {
        setErrorString("Enter a long-lived access token");
        return;
    }
    QSettings settings = connectionSettings();
    settings.setValue("serverUrl", url);
    settings.setValue("accessToken", token);
    settings.sync();

    m_closing = true;
    m_socket.abort();
    m_reconnectDelay = 0;
    setErrorString({ });
    open();
}

void HomeAssistant::logout()
{
    connectionSettings().clear();
    m_closing = true;
    m_reconnectTimer.stop();
    m_socket.close();
    m_accessToken.clear();
    if (!m_serverUrl.isEmpty()) {
        m_serverUrl.clear();
        emit serverUrlChanged();
    }
    m_entityStates.clear();
    rebuildStates();
    rebuildAvailableEntities({ });
    setConnectionState(ConnectionState::Disconnected);
    m_reconnectTimer.start(settingsPollInterval);
}

void HomeAssistant::callService(const QString& domain, const QString& service, const QString& entityId, const QVariantMap& data)
{
    if (m_connectionState != ConnectionState::Connected) {
        setErrorString("Not connected to Home Assistant");
        return;
    }
    QJsonObject message {
        { "type", "call_service" },
        { "domain", domain },
        { "service", service },
        { "service_data", QJsonObject::fromVariantMap(data) },
    };
    if (!entityId.isEmpty())
        message.insert("target", QJsonObject { { "entity_id", entityId } });
    send(message);
}

void HomeAssistant::toggle(const QString& entityId)
{
    const QString domain = entityId.section('.', 0, 0);
    if (domain == "scene" || domain == "script") {
        callService(domain, "turn_on", entityId);
    } else if (domain == "button" || domain == "input_button") {
        callService(domain, "press", entityId);
    } else if (domain == "lock") {
        const bool locked = m_entityStates.value(entityId).value("state").toString() == "locked";
        callService(domain, locked ? "unlock" : "lock", entityId);
    } else {
        callService("homeassistant", "toggle", entityId);
    }
}

// Re-reads the shared settings every time, so a login or logout in another
// widget process is picked up on the next attempt.
void HomeAssistant::open()
{
    const QSettings settings = connectionSettings();
    const QString serverUrl = settings.value("serverUrl").toString();
    m_accessToken = settings.value("accessToken").toString();
    if (m_serverUrl != serverUrl) {
        m_serverUrl = serverUrl;
        emit serverUrlChanged();
    }
    if (m_serverUrl.isEmpty() || m_accessToken.isEmpty()) {
        setConnectionState(ConnectionState::Disconnected);
        m_reconnectTimer.start(settingsPollInterval);
        return;
    }
    m_reconnectTimer.stop();
    m_closing = false;
    m_nextId = 1;
    setConnectionState(ConnectionState::Connecting);
    m_socket.open(websocketUrl(m_serverUrl));
}

void HomeAssistant::reconnect()
{
    if (m_reconnectTimer.isActive())
        return;
    m_reconnectDelay = m_reconnectDelay == 0 ? 2000 : std::min(m_reconnectDelay * 2, maxReconnectDelay);
    m_reconnectTimer.start(m_reconnectDelay);
}

void HomeAssistant::onTextMessage(const QString& text)
{
    const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = message.value("type").toString();
    if (type == "auth_required") {
        const QJsonObject auth { { "type", "auth" }, { "access_token", m_accessToken } };
        m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(auth).toJson(QJsonDocument::Compact)));
    } else if (type == "auth_ok") {
        onAuthenticated();
    } else if (type == "auth_invalid") {
        qCWarning(integrationsHomeAssistant) << "Access token rejected:" << message.value("message").toString();
        m_closing = true;
        m_socket.close();
        setErrorString(message.value("message").toString("The access token was rejected"));
        setConnectionState(ConnectionState::Disconnected);
    } else if (type == "result") {
        onResult(message);
    } else if (type == "event") {
        if (message.value("id").toInt() == m_subscriptionId)
            onEntitiesEvent(message.value("event").toObject());
    } else if (type == "pong") {
        if (message.value("id").toInt() == m_pingId)
            m_pongPending = false;
    }
}

void HomeAssistant::onAuthenticated()
{
    m_reconnectDelay = 0;
    setErrorString({ });
    setConnectionState(ConnectionState::Connected);
    m_getStatesId = send({ { "type", "get_states" } });
    subscribe();
    m_pingTimer.start();
}

void HomeAssistant::onResult(const QJsonObject& message)
{
    const int id = message.value("id").toInt();
    if (!message.value("success").toBool()) {
        const QJsonObject error = message.value("error").toObject();
        qCWarning(integrationsHomeAssistant) << "Request" << id << "failed:" << error;
        setErrorString(error.value("message").toString("Home Assistant rejected the request"));
        return;
    }
    if (id == m_getStatesId)
        rebuildAvailableEntities(message.value("result").toArray());
}

// subscribe_entities sends compressed states: "a" adds entities with their
// full state, "c" carries a diff ("+" changed keys, "-" removed attributes)
// and "r" lists removed entities. s = state, a = attributes, lc = last changed.
void HomeAssistant::onEntitiesEvent(const QJsonObject& event)
{
    const QJsonObject added = event.value("a").toObject();
    for (auto it = added.begin(); it != added.end(); ++it) {
        const QJsonObject compressed = it.value().toObject();
        m_entityStates.insert(it.key(),
            QVariantMap {
                { "state", compressed.value("s").toString() },
                { "attributes", compressed.value("a").toObject().toVariantMap() },
                { "lastChanged", fromTimestamp(compressed.value("lc")) },
            });
    }

    const QJsonObject changed = event.value("c").toObject();
    for (auto it = changed.begin(); it != changed.end(); ++it) {
        if (!m_entityStates.contains(it.key()))
            continue;
        QVariantMap& entity = m_entityStates[it.key()];
        const QJsonObject diff = it.value().toObject();
        const QJsonObject plus = diff.value("+").toObject();
        QVariantMap attributes = entity.value("attributes").toMap();
        const QJsonObject changedAttributes = plus.value("a").toObject();
        for (auto attribute = changedAttributes.begin(); attribute != changedAttributes.end(); ++attribute)
            attributes.insert(attribute.key(), attribute.value().toVariant());
        for (const QJsonValue& removed : diff.value("-").toObject().value("a").toArray())
            attributes.remove(removed.toString());
        entity.insert("attributes", attributes);
        if (plus.contains("lc"))
            entity.insert("lastChanged", fromTimestamp(plus.value("lc")));
        if (plus.contains("s")) {
            const QString previous = entity.value("state").toString();
            const QString state = plus.value("s").toString();
            entity.insert("state", state);
            if (state != previous)
                emit entityStateChanged(it.key(), state, previous);
        }
    }

    for (const QJsonValue& removed : event.value("r").toArray())
        m_entityStates.remove(removed.toString());

    rebuildStates();
}

void HomeAssistant::subscribe()
{
    if (m_subscriptionId != 0) {
        send({ { "type", "unsubscribe_events" }, { "subscription", m_subscriptionId } });
        m_subscriptionId = 0;
    }
    for (auto it = m_entityStates.begin(); it != m_entityStates.end();) {
        if (m_entities.contains(it.key()))
            ++it;
        else
            it = m_entityStates.erase(it);
    }
    rebuildStates();
    if (m_entities.isEmpty())
        return;
    m_subscriptionId = send({
        { "type", "subscribe_entities" },
        { "entity_ids", QJsonArray::fromStringList(m_entities) },
    });
}

int HomeAssistant::send(QJsonObject message)
{
    const int id = m_nextId++;
    message.insert("id", id);
    m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    return id;
}

// A socket left over from before the PC slept can look connected while no
// data gets through. A missing pong is the only way to notice.
void HomeAssistant::sendPing()
{
    if (m_pongPending) {
        qCWarning(integrationsHomeAssistant) << "No pong from the server, reconnecting";
        m_socket.abort();
        return;
    }
    m_pongPending = true;
    m_pingId = send({ { "type", "ping" } });
}

void HomeAssistant::setConnectionState(ConnectionState state)
{
    if (m_connectionState == state)
        return;
    m_connectionState = state;
    emit connectionStateChanged();
}

void HomeAssistant::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

void HomeAssistant::rebuildStates()
{
    QVariantList states;
    for (const QString& entityId : std::as_const(m_entities)) {
        const auto it = m_entityStates.constFind(entityId);
        if (it == m_entityStates.cend())
            continue;
        const QVariantMap attributes = it->value("attributes").toMap();
        states.append(QVariantMap {
            { "entityId", entityId },
            { "domain", entityId.section('.', 0, 0) },
            { "name", attributes.value("friendly_name", entityId) },
            { "state", it->value("state") },
            { "unit", attributes.value("unit_of_measurement").toString() },
            { "deviceClass", attributes.value("device_class").toString() },
            { "attributes", attributes },
            { "lastChanged", it->value("lastChanged") },
        });
    }
    if (m_states == states)
        return;
    m_states = states;
    emit statesChanged();
}

void HomeAssistant::rebuildAvailableEntities(const QJsonArray& states)
{
    QList<QVariantMap> entities;
    for (const QJsonValue& value : states) {
        const QJsonObject state = value.toObject();
        const QString entityId = state.value("entity_id").toString();
        entities.append(QVariantMap {
            { "entityId", entityId },
            { "domain", entityId.section('.', 0, 0) },
            { "name", state.value("attributes").toObject().value("friendly_name").toString(entityId) },
        });
    }
    std::ranges::sort(entities, [](const QVariantMap& a, const QVariantMap& b) {
        return a.value("name").toString().compare(b.value("name").toString(), Qt::CaseInsensitive) < 0;
    });
    QVariantList availableEntities;
    for (const QVariantMap& entity : std::as_const(entities))
        availableEntities.append(entity);
    if (m_availableEntities == availableEntities)
        return;
    m_availableEntities = availableEntities;
    emit availableEntitiesChanged();
}

#include "moc_homeassistant.cpp"
