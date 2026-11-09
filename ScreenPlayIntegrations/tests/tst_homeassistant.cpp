// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QWebSocket>
#include <QWebSocketServer>
#include <QtTest>

#include "ScreenPlayIntegrations/accountstore.h"
#include "ScreenPlayIntegrations/homeassistant.h"
#include "ScreenPlayIntegrations/homeassistantaccountlogin.h"

namespace {
constexpr auto validToken = "valid-token";

QJsonObject compressedState(const QString& state, const QJsonObject& attributes)
{
    return { { "s", state }, { "a", attributes }, { "lc", 1700000000.5 } };
}
}

// Speaks just enough of the Home Assistant WebSocket API: auth, get_config,
// get_states, the registries, subscribe_entities and call_service.
class FakeHomeAssistant : public QObject {
    Q_OBJECT

public:
    FakeHomeAssistant()
    {
        connect(&m_server, &QWebSocketServer::newConnection, this, [this]() {
            m_client = m_server.nextPendingConnection();
            connect(m_client, &QWebSocket::textMessageReceived, this, &FakeHomeAssistant::onMessage);
            send({ { "type", "auth_required" }, { "ha_version", "2026.10.0" } });
        });
        m_server.listen(QHostAddress::LocalHost);
    }

    QString address() const { return QString("127.0.0.1:%1").arg(m_server.serverPort()); }

    void send(const QJsonObject& message)
    {
        m_client->sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
    }

    void sendEntitiesEvent(const QJsonObject& event)
    {
        send({ { "id", subscriptionId }, { "type", "event" }, { "event", event } });
    }

    // Answers each held service call, like a device that took its time.
    void answerHeldCalls(const QString& error = { })
    {
        for (const int id : std::as_const(heldCalls)) {
            if (error.isEmpty())
                send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", QJsonObject() } });
            else
                send({ { "id", id }, { "type", "result" }, { "success", false }, { "error", QJsonObject { { "code", "home_assistant_error" }, { "message", error } } } });
        }
        heldCalls.clear();
    }

    QList<QJsonObject> received;
    // Service calls get no answer until answerHeldCalls().
    bool holdServiceCalls = false;
    QList<int> heldCalls;
    int subscriptionId = 0;
    QString locationName = "Home";
    QJsonObject states {
        { "light.kitchen", compressedState("on", { { "friendly_name", "Kitchen" }, { "brightness", 200 } }) },
        { "sensor.temperature", compressedState("21.456", { { "friendly_name", "Temperature" }, { "unit_of_measurement", "°C" } }) },
        { "scene.movie", compressedState("2026-10-17T10:00:00+00:00", { { "friendly_name", "Movie night" } }) },
        { "switch.zpm", compressedState("off", { { "friendly_name", "ZPM" } }) },
    };
    // The kitchen light is in Eli Office through its device, the switch
    // directly. The sensor, the hidden and the config entity are not switched
    // with the area, and an area with nothing to switch is not listed.
    QJsonArray areaRegistry {
        QJsonObject { { "area_id", "eli_office" }, { "name", "Eli Office" } },
        QJsonObject { { "area_id", "garage" }, { "name", "Garage" } },
    };
    QJsonArray deviceRegistry {
        QJsonObject { { "id", "kitchen_bulb" }, { "area_id", "eli_office" } },
    };
    QJsonArray entityRegistry {
        QJsonObject { { "ei", "light.kitchen" }, { "di", "kitchen_bulb" } },
        QJsonObject { { "ei", "switch.zpm" }, { "ai", "eli_office" } },
        QJsonObject { { "ei", "sensor.temperature" }, { "ai", "eli_office" } },
        QJsonObject { { "ei", "switch.hidden" }, { "ai", "eli_office" }, { "hb", true } },
        QJsonObject { { "ei", "switch.identify" }, { "ai", "eli_office" }, { "ec", 0 } },
    };

    QList<QJsonObject> serviceCalls() const
    {
        QList<QJsonObject> calls;
        for (const QJsonObject& message : received) {
            if (message.value("type") == "call_service")
                calls.append(message);
        }
        return calls;
    }

signals:
    void messageReceived(const QJsonObject& message);

private:
    void onMessage(const QString& text)
    {
        const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
        received.append(message);
        const QString type = message.value("type").toString();
        const int id = message.value("id").toInt();
        if (type == "auth") {
            if (message.value("access_token").toString() == validToken)
                send({ { "type", "auth_ok" } });
            else
                send({ { "type", "auth_invalid" }, { "message", "Invalid access token or password" } });
        } else if (type == "get_config") {
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", QJsonObject { { "location_name", locationName } } } });
        } else if (type == "get_states") {
            QJsonArray result;
            for (auto it = states.begin(); it != states.end(); ++it) {
                const QJsonObject state = it.value().toObject();
                result.append(QJsonObject { { "entity_id", it.key() }, { "state", state.value("s") }, { "attributes", state.value("a") } });
            }
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", result } });
        } else if (type == "subscribe_entities") {
            subscriptionId = id;
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", QJsonValue::Null } });
            QJsonObject added;
            for (const QJsonValue& entityId : message.value("entity_ids").toArray()) {
                if (states.contains(entityId.toString()))
                    added.insert(entityId.toString(), states.value(entityId.toString()));
            }
            sendEntitiesEvent({ { "a", added } });
        } else if (type == "config/area_registry/list") {
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", areaRegistry } });
        } else if (type == "config/device_registry/list") {
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", deviceRegistry } });
        } else if (type == "config/entity_registry/list_for_display") {
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", QJsonObject { { "entities", entityRegistry } } } });
        } else if (type == "call_service" && holdServiceCalls) {
            heldCalls.append(id);
        } else if (type == "call_service" || type == "unsubscribe_events") {
            send({ { "id", id }, { "type", "result" }, { "success", true }, { "result", QJsonObject() } });
        }
        emit messageReceived(message);
    }

    QWebSocketServer m_server { "FakeHomeAssistant", QWebSocketServer::NonSecureMode };
    QPointer<QWebSocket> m_client;
};

class HomeAssistantTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void addingAnAccountChecksTheToken();
    void connectsAndReceivesStates();
    void appliesStateChanges();
    void toggleCallsTheRightService();
    void areaSwitchesItsMembers();
    void areaAddedWhileConnectedFollowsItsMembers();
    void areaWithoutLightsSwitchesTheRest();
    void slowDeviceKeepsTheEntityBusy();
    void severalAccountsNeedAChoice();
    void removingTheAccountDisconnects();

private:
    QString addAccount(FakeHomeAssistant& server, const QString& token = validToken);
    void removeAllAccounts();

    QTemporaryDir m_settingsDir;
};

void HomeAssistantTest::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    // Its own account list and password store entries, so the test never
    // touches the user's accounts.
    qputenv(AccountStore::scopeVariable, "Test-tst_homeassistant");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void HomeAssistantTest::init()
{
    removeAllAccounts();
}

void HomeAssistantTest::cleanupTestCase()
{
    removeAllAccounts();
}

void HomeAssistantTest::removeAllAccounts()
{
    const QVariantList accounts = AccountStore::instance()->accounts();
    for (const QVariant& account : accounts)
        AccountStore::instance()->remove(account.toMap().value("id").toString());
}

QString HomeAssistantTest::addAccount(FakeHomeAssistant& server, const QString& token)
{
    HomeAssistantAccountLogin login;
    QSignalSpy added(&login, &HomeAssistantAccountLogin::accountAdded);
    login.add(server.address(), token);
    if (!QTest::qWaitFor([&]() { return added.size() == 1; }, 5000))
        return { };
    return added.at(0).at(0).toString();
}

void HomeAssistantTest::addingAnAccountChecksTheToken()
{
    FakeHomeAssistant server;
    HomeAssistantAccountLogin login;
    login.add(server.address(), "wrong-token");
    QTRY_COMPARE(login.state(), HomeAssistantAccountLogin::State::Failed);
    QCOMPARE(login.errorString(), "Home Assistant did not accept the access token");
    QVERIFY(AccountStore::instance()->accounts().isEmpty());

    login.add("", validToken);
    QCOMPARE(login.errorString(), "Enter the address of your Home Assistant server");

    const QString id = addAccount(server);
    QVERIFY(!id.isEmpty());
    const QVariantMap account = AccountStore::instance()->account(id);
    QCOMPARE(account.value("service").toString(), "homeassistant");
    QCOMPARE(account.value("name").toString(), QString("Home (%1)").arg(server.address()));

    // The same server again updates the account instead of adding a second.
    QCOMPARE(addAccount(server), id);
    QCOMPARE(AccountStore::instance()->accounts().size(), 1);
}

void HomeAssistantTest::connectsAndReceivesStates()
{
    FakeHomeAssistant server;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    homeAssistant.setEntities({ "sensor.temperature", " Light.Kitchen ", "light.missing" });
    QCOMPARE(homeAssistant.entities(), QStringList({ "sensor.temperature", "light.kitchen", "light.missing" }));

    QTRY_COMPARE(homeAssistant.connectionState(), HomeAssistant::ConnectionState::Connected);
    QCOMPARE(homeAssistant.serverUrl(), server.address());
    QTRY_COMPARE(homeAssistant.availableEntities().size(), 5);
    QTRY_COMPARE(homeAssistant.states().size(), 2);

    const QVariantList available = homeAssistant.availableEntities();
    QCOMPARE(available.at(0).toMap().value("entityId").toString(), "area.eli_office");
    QCOMPARE(available.at(0).toMap().value("name").toString(), "Eli Office");
    QCOMPARE(available.at(1).toMap().value("name").toString(), "Kitchen");
    QCOMPARE(available.at(2).toMap().value("name").toString(), "Movie night");

    const QVariantMap temperature = homeAssistant.states().at(0).toMap();
    QCOMPARE(temperature.value("entityId").toString(), "sensor.temperature");
    QCOMPARE(temperature.value("domain").toString(), "sensor");
    QCOMPARE(temperature.value("state").toString(), "21.456");
    QCOMPARE(temperature.value("unit").toString(), "°C");
    QCOMPARE(temperature.value("lastChanged").toDateTime().toSecsSinceEpoch(), 1700000000);
    QCOMPARE(homeAssistant.states().at(1).toMap().value("name").toString(), "Kitchen");
}

void HomeAssistantTest::appliesStateChanges()
{
    FakeHomeAssistant server;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    homeAssistant.setEntities({ "light.kitchen", "sensor.temperature" });
    QTRY_COMPARE(homeAssistant.states().size(), 2);

    QSignalSpy changed(&homeAssistant, &HomeAssistant::entityStateChanged);
    server.sendEntitiesEvent({
        { "c",
            QJsonObject {
                { "light.kitchen",
                    QJsonObject {
                        { "+", QJsonObject { { "s", "off" }, { "lc", 1700000100.0 } } },
                        { "-", QJsonObject { { "a", QJsonArray { "brightness" } } } },
                    } },
            } },
    });
    QTRY_COMPARE(changed.size(), 1);
    QCOMPARE(changed.at(0), QVariantList({ "light.kitchen", "off", "on" }));
    const QVariantMap kitchen = homeAssistant.states().at(0).toMap();
    QCOMPARE(kitchen.value("state").toString(), "off");
    QVERIFY(!kitchen.value("attributes").toMap().contains("brightness"));
    QCOMPARE(kitchen.value("name").toString(), "Kitchen");

    server.sendEntitiesEvent({ { "r", QJsonArray { "sensor.temperature" } } });
    QTRY_COMPARE(homeAssistant.states().size(), 1);

    homeAssistant.setEntities({ "light.kitchen" });
    QTRY_VERIFY(std::ranges::any_of(server.received, [](const QJsonObject& message) {
        return message.value("type") == "unsubscribe_events";
    }));
}

void HomeAssistantTest::toggleCallsTheRightService()
{
    FakeHomeAssistant server;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    QTRY_COMPARE(homeAssistant.connectionState(), HomeAssistant::ConnectionState::Connected);

    homeAssistant.toggle("light.kitchen");
    QTRY_COMPARE(server.serviceCalls().size(), 1);
    QJsonObject message = server.serviceCalls().at(0);
    QCOMPARE(message.value("domain").toString(), "homeassistant");
    QCOMPARE(message.value("service").toString(), "toggle");
    QCOMPARE(message.value("target").toObject().value("entity_id").toArray(), QJsonArray { "light.kitchen" });

    homeAssistant.toggle("scene.movie");
    QTRY_COMPARE(server.serviceCalls().size(), 2);
    message = server.serviceCalls().at(1);
    QCOMPARE(message.value("domain").toString(), "scene");
    QCOMPARE(message.value("service").toString(), "turn_on");
}

void HomeAssistantTest::areaSwitchesItsMembers()
{
    FakeHomeAssistant server;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    homeAssistant.setEntities({ "area.eli_office" });
    QTRY_COMPARE(homeAssistant.states().size(), 1);

    QVariantMap area = homeAssistant.states().at(0).toMap();
    QCOMPARE(area.value("domain").toString(), "area");
    QCOMPARE(area.value("name").toString(), "Eli Office");
    QCOMPARE(area.value("state").toString(), "on");
    QCOMPARE(area.value("onCount").toInt(), 1);
    // The switch is in the area too, but an area with lights only switches those.
    QCOMPARE(area.value("memberCount").toInt(), 1);

    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.serviceCalls().size(), 1);
    QJsonObject message = server.serviceCalls().at(0);
    QCOMPARE(message.value("service").toString(), "turn_off");
    QCOMPARE(message.value("target").toObject().value("entity_id").toArray(), QJsonArray({ "light.kitchen" }));

    server.sendEntitiesEvent({ { "c", QJsonObject { { "light.kitchen", QJsonObject { { "+", QJsonObject { { "s", "off" } } } } } } } });
    QTRY_COMPARE(homeAssistant.states().at(0).toMap().value("state").toString(), "off");
    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.serviceCalls().size(), 2);
    QCOMPARE(server.serviceCalls().at(1).value("service").toString(), "turn_on");
}

// The widget gets its entities from its settings, usually once it is already
// connected and knows the areas.
void HomeAssistantTest::areaAddedWhileConnectedFollowsItsMembers()
{
    FakeHomeAssistant server;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    QTRY_COMPARE(homeAssistant.availableEntities().size(), 5);

    homeAssistant.setEntities({ "area.eli_office" });
    QTRY_COMPARE(homeAssistant.states().size(), 1);
    QCOMPARE(homeAssistant.states().at(0).toMap().value("onCount").toInt(), 1);

    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.serviceCalls().size(), 1);
    QCOMPARE(server.serviceCalls().at(0).value("service").toString(), "turn_off");
    server.sendEntitiesEvent({ { "c", QJsonObject { { "light.kitchen", QJsonObject { { "+", QJsonObject { { "s", "off" } } } } } } } });
    QTRY_COMPARE(homeAssistant.states().at(0).toMap().value("state").toString(), "off");
    QCOMPARE(homeAssistant.states().at(0).toMap().value("onCount").toInt(), 0);

    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.serviceCalls().size(), 2);
    QCOMPARE(server.serviceCalls().at(1).value("service").toString(), "turn_on");
}

void HomeAssistantTest::areaWithoutLightsSwitchesTheRest()
{
    FakeHomeAssistant server;
    server.deviceRegistry = { QJsonObject { { "id", "kitchen_bulb" }, { "area_id", "garage" } } };
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    homeAssistant.setEntities({ "area.eli_office" });
    QTRY_COMPARE(homeAssistant.states().size(), 1);
    QCOMPARE(homeAssistant.states().at(0).toMap().value("memberCount").toInt(), 1);
    QCOMPARE(homeAssistant.states().at(0).toMap().value("state").toString(), "off");

    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.serviceCalls().size(), 1);
    QCOMPARE(server.serviceCalls().at(0).value("service").toString(), "turn_on");
    QCOMPARE(server.serviceCalls().at(0).value("target").toObject().value("entity_id").toArray(), QJsonArray({ "switch.zpm" }));
}

void HomeAssistantTest::slowDeviceKeepsTheEntityBusy()
{
    FakeHomeAssistant server;
    server.holdServiceCalls = true;
    QVERIFY(!addAccount(server).isEmpty());
    HomeAssistant homeAssistant;
    homeAssistant.setEntities({ "area.eli_office" });
    QTRY_COMPARE(homeAssistant.states().size(), 1);

    homeAssistant.setOn("area.eli_office", false);
    QCOMPARE(homeAssistant.busyEntities(), QStringList { "area.eli_office" });
    QTRY_COMPARE(server.heldCalls.size(), 1);
    // The light went off in the room though the server never says so, and
    // switching it back on must not wait for that answer.
    homeAssistant.setOn("area.eli_office", true);
    QTRY_COMPARE(server.heldCalls.size(), 2);
    QCOMPARE(server.serviceCalls().at(0).value("service").toString(), "turn_off");
    QCOMPARE(server.serviceCalls().at(1).value("service").toString(), "turn_on");
    QCOMPARE(homeAssistant.busyEntities(), QStringList { "area.eli_office" });

    server.answerHeldCalls("Operation aborted");
    QTRY_VERIFY(homeAssistant.busyEntities().isEmpty());
    QCOMPARE(homeAssistant.errorString(), "Operation aborted");

    // The next press goes out again, and its success clears the old error.
    homeAssistant.toggle("area.eli_office");
    QTRY_COMPARE(server.heldCalls.size(), 1);
    server.answerHeldCalls();
    QTRY_VERIFY(homeAssistant.errorString().isEmpty());
    QVERIFY(homeAssistant.busyEntities().isEmpty());
}

// With two servers the widget must not guess; it connects once one is picked.
void HomeAssistantTest::severalAccountsNeedAChoice()
{
    FakeHomeAssistant home;
    FakeHomeAssistant cabin;
    cabin.locationName = "Cabin";
    QVERIFY(!addAccount(home).isEmpty());
    const QString cabinId = addAccount(cabin);
    QVERIFY(!cabinId.isEmpty());
    QCOMPARE(AccountStore::instance()->accountsFor("homeassistant").size(), 2);

    HomeAssistant homeAssistant;
    QCOMPARE(homeAssistant.connectionState(), HomeAssistant::ConnectionState::NoAccount);
    homeAssistant.setAccountId(cabinId);
    QTRY_COMPARE(homeAssistant.connectionState(), HomeAssistant::ConnectionState::Connected);
    QCOMPARE(homeAssistant.serverUrl(), cabin.address());
}

void HomeAssistantTest::removingTheAccountDisconnects()
{
    FakeHomeAssistant server;
    const QString id = addAccount(server);
    QVERIFY(!id.isEmpty());
    HomeAssistant first;
    QTRY_COMPARE(first.connectionState(), HomeAssistant::ConnectionState::Connected);
    HomeAssistant second;
    QTRY_COMPARE(second.connectionState(), HomeAssistant::ConnectionState::Connected);

    AccountStore::instance()->remove(id);
    QCOMPARE(first.connectionState(), HomeAssistant::ConnectionState::NoAccount);
    QCOMPARE(second.connectionState(), HomeAssistant::ConnectionState::NoAccount);
}

QTEST_GUILESS_MAIN(HomeAssistantTest)
#include "tst_homeassistant.moc"
