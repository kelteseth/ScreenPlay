// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "homeassistant.h"
#include "accountstore.h"
#include "homeassistantapi.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QLoggingCategory>

#include <algorithm>
#include <iterator>

Q_LOGGING_CATEGORY(integrationsHomeAssistant, "screenplay.integrations.homeassistant")
// Every message to and from the server except the login, off by default:
// QT_LOGGING_RULES="screenplay.integrations.homeassistant.traffic.debug=true"
Q_LOGGING_CATEGORY(integrationsHomeAssistantTraffic, "screenplay.integrations.homeassistant.traffic", QtInfoMsg)

namespace {
constexpr int pingInterval = 30000;
constexpr int maxReconnectDelay = 60000;
const QString areaPrefix = "area.";

bool isAreaMemberDomain(const QString& domain)
{
    return domain == "light" || domain == "switch" || domain == "fan" || domain == "input_boolean";
}

// An area with lights switches only its lights, like the light toggle on a
// Home Assistant area card. A plug in the same room, maybe powering a PC, is
// not meant to go off with the lights, and one that refuses would keep the
// area "on" so it could never be switched on again.
QStringList switchedMembers(const QStringList& members)
{
    QStringList lights;
    std::ranges::copy_if(members, std::back_inserter(lights), [](const QString& member) { return member.startsWith("light."); });
    return lights.isEmpty() ? members : lights;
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
        // Their answers would arrive on a connection that no longer exists.
        m_pendingCalls.clear();
        rebuildBusyEntities();
        m_getStatesId = 0;
        m_areaRegistryId = 0;
        m_deviceRegistryId = 0;
        m_entityRegistryId = 0;
        // Switching accounts aborts the old socket right before opening the new one.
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
    connect(AccountStore::instance(), &AccountStore::accountsChanged, this, &HomeAssistant::useAccount);
    useAccount();
}

void HomeAssistant::setAccountId(const QString& accountId)
{
    if (m_accountId == accountId)
        return;
    m_accountId = accountId;
    emit accountIdChanged();
    useAccount();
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

// Picks up the account named in the widget's settings, or the only one there
// is, and follows it when accounts are added or removed in ScreenPlay. A
// rejected token keeps its account id, so adding the server again with a new
// token has to be picked up as well.
void HomeAssistant::useAccount()
{
    const QString resolved = AccountStore::instance()->resolve(HomeAssistantApi::service, m_accountId);
    if (resolved == m_resolvedAccount && m_connectionState != ConnectionState::NoAccount && m_connectionState != ConnectionState::Disconnected)
        return;
    closeConnection();
    m_resolvedAccount = resolved;
    if (resolved.isEmpty()) {
        setConnectionState(ConnectionState::NoAccount);
        return;
    }
    const QString serverUrl = AccountStore::instance()->account(resolved).value("details").toMap().value("serverUrl").toString();
    if (m_serverUrl != serverUrl) {
        m_serverUrl = serverUrl;
        emit serverUrlChanged();
    }
    setConnectionState(ConnectionState::Connecting);
    AccountStore::instance()->readSecret(resolved, this, [this, resolved](std::optional<QJsonObject> secret) {
        if (resolved != m_resolvedAccount)
            return;
        if (!secret) {
            setErrorString("Could not read the Home Assistant access token");
            setConnectionState(ConnectionState::Disconnected);
            return;
        }
        m_accessToken = secret->value("accessToken").toString();
        m_reconnectDelay = 0;
        open();
    });
}

void HomeAssistant::closeConnection()
{
    m_closing = true;
    m_reconnectTimer.stop();
    m_socket.abort();
    m_accessToken.clear();
    setErrorString({ });
    m_entityStates.clear();
    m_allStates = { };
    m_areaRegistry = { };
    m_deviceRegistry = { };
    m_entityRegistry = { };
    rebuildAreas();
}

void HomeAssistant::callService(const QString& domain, const QString& service, const QString& entityId, const QVariantMap& data)
{
    setCallPending(sendServiceCall(domain, service, entityId.isEmpty() ? QStringList() : QStringList { entityId }, data), entityId);
}

void HomeAssistant::setOn(const QString& entityId, bool on)
{
    if (entityId.startsWith(areaPrefix)) {
        const QStringList members = switchedMembers(m_areaMembers.value(entityId.mid(areaPrefix.size())));
        if (members.isEmpty()) {
            qCWarning(integrationsHomeAssistant) << "Nothing to switch in" << entityId;
            return;
        }
        setCallPending(sendServiceCall("homeassistant", on ? "turn_on" : "turn_off", members, { }), entityId);
    } else if (entityId.section('.', 0, 0) == "lock") {
        callService("lock", on ? "lock" : "unlock", entityId);
    } else {
        callService("homeassistant", on ? "turn_on" : "turn_off", entityId);
    }
}

void HomeAssistant::toggle(const QString& entityId)
{
    const QString domain = entityId.section('.', 0, 0);
    if (entityId.startsWith(areaPrefix)) {
        const QStringList members = switchedMembers(m_areaMembers.value(entityId.mid(areaPrefix.size())));
        if (members.isEmpty()) {
            qCWarning(integrationsHomeAssistant) << "Nothing to switch in" << entityId;
            return;
        }
        const bool anyOn = std::ranges::any_of(members, [this](const QString& member) {
            return m_entityStates.value(member).value("state").toString() == "on";
        });
        setCallPending(sendServiceCall("homeassistant", anyOn ? "turn_off" : "turn_on", members, { }), entityId);
    } else if (domain == "scene" || domain == "script") {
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

void HomeAssistant::open()
{
    if (m_serverUrl.isEmpty() || m_accessToken.isEmpty())
        return;
    m_reconnectTimer.stop();
    m_closing = false;
    m_nextId = 1;
    setConnectionState(ConnectionState::Connecting);
    m_socket.open(HomeAssistantApi::websocketUrl(m_serverUrl));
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
    qCDebug(integrationsHomeAssistantTraffic).noquote() << "<<" << text.left(2000);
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
        setErrorString("Home Assistant did not accept the access token. Add the server again in ScreenPlay ▸ Settings ▸ Accounts.");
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
    m_areaRegistryId = send({ { "type", "config/area_registry/list" } });
    m_deviceRegistryId = send({ { "type", "config/device_registry/list" } });
    m_entityRegistryId = send({ { "type", "config/entity_registry/list_for_display" } });
    subscribe();
    m_pingTimer.start();
}

void HomeAssistant::onResult(const QJsonObject& message)
{
    const int id = message.value("id").toInt();
    const bool registry = id == m_areaRegistryId || id == m_deviceRegistryId || id == m_entityRegistryId;
    const bool serviceCall = m_pendingCalls.remove(id);
    if (serviceCall)
        rebuildBusyEntities();
    if (!message.value("success").toBool()) {
        const QJsonObject error = message.value("error").toObject();
        qCWarning(integrationsHomeAssistant) << "Request" << id << "failed:" << error;
        // Without the registries there are just no areas; entities still work.
        if (!registry)
            setErrorString(error.value("message").toString("Home Assistant rejected the request"));
        return;
    }
    // An old failure no longer applies once the server does what it is asked.
    if (serviceCall) {
        setErrorString({ });
        return;
    }
    const QJsonValue result = message.value("result");
    if (id == m_getStatesId) {
        m_allStates = result.toArray();
        rebuildAvailableEntities();
        return;
    }
    if (id == m_areaRegistryId)
        m_areaRegistry = result.toArray();
    else if (id == m_deviceRegistryId)
        m_deviceRegistry = result.toArray();
    else if (id == m_entityRegistryId)
        m_entityRegistry = result.toObject().value("entities").toArray();
    else
        return;
    rebuildAreas();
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
    const QStringList entities = subscribedEntities();
    for (auto it = m_entityStates.begin(); it != m_entityStates.end();) {
        if (entities.contains(it.key()))
            ++it;
        else
            it = m_entityStates.erase(it);
    }
    rebuildStates();
    if (entities.isEmpty())
        return;
    m_subscriptionId = send({
        { "type", "subscribe_entities" },
        { "entity_ids", QJsonArray::fromStringList(entities) },
    });
}

QStringList HomeAssistant::subscribedEntities() const
{
    QStringList entities;
    for (const QString& entityId : std::as_const(m_entities)) {
        const QStringList ids = entityId.startsWith(areaPrefix) ? switchedMembers(m_areaMembers.value(entityId.mid(areaPrefix.size()))) : QStringList { entityId };
        for (const QString& id : ids) {
            if (!entities.contains(id))
                entities.append(id);
        }
    }
    return entities;
}

// Returns the call's message id, or 0 if it could not be sent.
int HomeAssistant::sendServiceCall(const QString& domain, const QString& service, const QStringList& entityIds, const QVariantMap& data)
{
    if (m_connectionState != ConnectionState::Connected) {
        setErrorString("Not connected to Home Assistant");
        return 0;
    }
    QJsonObject message {
        { "type", "call_service" },
        { "domain", domain },
        { "service", service },
        { "service_data", QJsonObject::fromVariantMap(data) },
    };
    if (!entityIds.isEmpty())
        message.insert("target", QJsonObject { { "entity_id", QJsonArray::fromStringList(entityIds) } });
    return send(message);
}

void HomeAssistant::setCallPending(int id, const QString& entityId)
{
    if (id == 0 || entityId.isEmpty())
        return;
    m_pendingCalls.insert(id, entityId);
    rebuildBusyEntities();
}

void HomeAssistant::rebuildBusyEntities()
{
    QStringList busy;
    for (const QString& entityId : std::as_const(m_pendingCalls)) {
        if (!busy.contains(entityId))
            busy.append(entityId);
    }
    if (m_busyEntities == busy)
        return;
    m_busyEntities = busy;
    emit busyEntitiesChanged();
}

int HomeAssistant::send(QJsonObject message)
{
    const int id = m_nextId++;
    message.insert("id", id);
    const QString text = QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact));
    qCDebug(integrationsHomeAssistantTraffic).noquote() << ">>" << text;
    m_socket.sendTextMessage(text);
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
        if (entityId.startsWith(areaPrefix)) {
            const QString areaId = entityId.mid(areaPrefix.size());
            int known = 0;
            int on = 0;
            int unavailable = 0;
            for (const QString& member : switchedMembers(m_areaMembers.value(areaId))) {
                const auto it = m_entityStates.constFind(member);
                if (it == m_entityStates.cend())
                    continue;
                ++known;
                const QString state = it->value("state").toString();
                on += state == "on";
                unavailable += state == "unavailable";
            }
            if (known == 0)
                continue;
            states.append(QVariantMap {
                { "entityId", entityId },
                { "domain", "area" },
                { "name", m_areaNames.value(areaId, areaId) },
                { "state", on > 0 ? "on" : (unavailable == known ? "unavailable" : "off") },
                { "unit", QString() },
                { "deviceClass", QString() },
                { "onCount", on },
                { "memberCount", known },
            });
            continue;
        }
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

// An entity is in the area set on it, or else in the area of its device,
// which is how Home Assistant itself groups them. Hidden entities and
// config/diagnostic ones stay out, as on the area card.
void HomeAssistant::rebuildAreas()
{
    QHash<QString, QString> areaNames;
    for (const QJsonValue& value : std::as_const(m_areaRegistry)) {
        const QJsonObject area = value.toObject();
        areaNames.insert(area.value("area_id").toString(), area.value("name").toString());
    }
    QHash<QString, QString> deviceAreas;
    for (const QJsonValue& value : std::as_const(m_deviceRegistry)) {
        const QJsonObject device = value.toObject();
        deviceAreas.insert(device.value("id").toString(), device.value("area_id").toString());
    }
    // list_for_display uses short keys: ei = entity id, ai = area id,
    // di = device id, hb = hidden, ec = entity category.
    QHash<QString, QStringList> areaMembers;
    for (const QJsonValue& value : std::as_const(m_entityRegistry)) {
        const QJsonObject entity = value.toObject();
        const QString entityId = entity.value("ei").toString();
        if (!isAreaMemberDomain(entityId.section('.', 0, 0)) || entity.value("hb").toBool() || entity.contains("ec"))
            continue;
        QString areaId = entity.value("ai").toString();
        if (areaId.isEmpty())
            areaId = deviceAreas.value(entity.value("di").toString());
        if (areaNames.contains(areaId))
            areaMembers[areaId].append(entityId);
    }
    for (QStringList& members : areaMembers)
        members.sort();

    m_areaNames = areaNames;
    if (m_areaMembers != areaMembers) {
        m_areaMembers = areaMembers;
        const bool watchesArea = std::ranges::any_of(m_entities, [](const QString& id) { return id.startsWith(areaPrefix); });
        if (watchesArea && m_connectionState == ConnectionState::Connected)
            subscribe();
    }
    rebuildStates();
    rebuildAvailableEntities();
}

void HomeAssistant::rebuildAvailableEntities()
{
    QList<QVariantMap> entities;
    for (auto it = m_areaMembers.cbegin(); it != m_areaMembers.cend(); ++it) {
        entities.append(QVariantMap {
            { "entityId", areaPrefix + it.key() },
            { "domain", "area" },
            { "name", m_areaNames.value(it.key(), it.key()) },
        });
    }
    for (const QJsonValue& value : std::as_const(m_allStates)) {
        const QJsonObject state = value.toObject();
        const QString entityId = state.value("entity_id").toString();
        entities.append(QVariantMap {
            { "entityId", entityId },
            { "domain", entityId.section('.', 0, 0) },
            { "name", state.value("attributes").toObject().value("friendly_name").toString(entityId) },
        });
    }
    // Areas first, so "Eli Office" does not drown between its own lights.
    std::ranges::sort(entities, [](const QVariantMap& a, const QVariantMap& b) {
        const bool aArea = a.value("domain") == "area";
        const bool bArea = b.value("domain") == "area";
        if (aArea != bArea)
            return aArea;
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
