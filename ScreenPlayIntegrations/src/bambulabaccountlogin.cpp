// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "bambulabaccountlogin.h"
#include "accountstore.h"
#include "bambulabapi.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkDatagram>
#include <QUrl>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsBambuLabLogin, "screenplay.integrations.bambulab.login")

BambuLabAccountLogin::BambuLabAccountLogin(QObject* parent)
    : QObject(parent)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(15000);
    connect(&m_timeout, &QTimer::timeout, this, [this]() { fail("The printer did not answer. Check the address and that the printer is on."); });
    // Printers announce themselves every few seconds; one that stays quiet
    // this long is off or on another network.
    m_searchTimeout.setSingleShot(true);
    m_searchTimeout.setInterval(30000);
    connect(&m_searchTimeout, &QTimer::timeout, this, &BambuLabAccountLogin::searchingChanged);
    connect(&m_discovery, &QUdpSocket::readyRead, this, &BambuLabAccountLogin::onDatagrams);
    connect(&m_mqtt, &MqttClient::connected, this, [this]() {
        m_mqtt.publish(BambuLabApi::requestTopic(m_serial), BambuLabApi::versionRequest());
        m_mqtt.publish(BambuLabApi::requestTopic(m_serial), BambuLabApi::pushAllRequest());
    });
    connect(&m_mqtt, &MqttClient::messageReceived, this, &BambuLabAccountLogin::onMessage);
    connect(&m_mqtt, &MqttClient::errorOccurred, this, [this](MqttClient::Error error) {
        if (m_state != State::Connecting)
            return;
        // Anything else is retried until the timeout.
        if (error == MqttClient::Error::NotAuthorized)
            fail("The printer did not accept the access code");
    });
}

void BambuLabAccountLogin::startDiscovery()
{
    if (m_discovery.state() == QAbstractSocket::BoundState)
        return;
    // Bambu Studio listens on the same port.
    if (!m_discovery.bind(QHostAddress::AnyIPv4, BambuLabApi::discoveryPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        qCWarning(integrationsBambuLabLogin) << "Cannot listen for printers:" << m_discovery.errorString();
        return;
    }
    if (m_discoveredPrinters.isEmpty()) {
        m_searchTimeout.start();
        emit searchingChanged();
    }
}

void BambuLabAccountLogin::stopDiscovery()
{
    m_discovery.close();
    stopSearching();
}

void BambuLabAccountLogin::stopSearching()
{
    if (!m_searchTimeout.isActive())
        return;
    m_searchTimeout.stop();
    emit searchingChanged();
}

void BambuLabAccountLogin::onDatagrams()
{
    bool changed = false;
    while (m_discovery.hasPendingDatagrams()) {
        const std::optional<BambuLabApi::DiscoveredPrinter> printer = BambuLabApi::parseDiscovery(m_discovery.receiveDatagram().data());
        if (!printer)
            continue;
        const QVariantMap entry {
            { "serial", printer->serial },
            { "host", printer->host },
            { "name", printer->name },
            { "model", printer->model },
        };
        const auto it = std::ranges::find_if(m_discoveredPrinters, [&](const QVariant& known) { return known.toMap().value("serial") == printer->serial; });
        if (it == m_discoveredPrinters.end()) {
            m_discoveredPrinters.append(entry);
            changed = true;
        } else if (it->toMap() != entry) {
            *it = entry;
            changed = true;
        }
    }
    if (changed) {
        emit discoveredPrintersChanged();
        stopSearching();
    }
}

void BambuLabAccountLogin::add(const QString& host, const QString& serial, const QString& accessCode)
{
    m_host = host.trimmed();
    m_serial = serial.trimmed().toUpper();
    m_accessCode = accessCode.trimmed();
    m_productName.clear();
    const QUrl url = QUrl::fromUserInput(m_host);
    if (m_host.isEmpty() || url.host().isEmpty()) {
        fail("Enter the printer's IP address");
        return;
    }
    if (m_serial.isEmpty()) {
        fail("Enter the printer's serial number");
        return;
    }
    if (m_accessCode.isEmpty()) {
        fail("Enter the printer's access code");
        return;
    }
    m_errorString.clear();
    m_state = State::Connecting;
    emit stateChanged();
    m_timeout.start();
    m_mqtt.disconnectFromBroker();
    m_mqtt.subscribe(BambuLabApi::reportTopic(m_serial));
    m_mqtt.connectToBroker({
        .host = url.host(),
        .port = static_cast<quint16>(url.port(BambuLabApi::port)),
        .tls = true,
        .verifyPeer = false,
        .username = BambuLabApi::username,
        .password = m_accessCode,
    });
}

void BambuLabAccountLogin::cancel()
{
    m_timeout.stop();
    m_mqtt.disconnectFromBroker();
    m_accessCode.clear();
    m_errorString.clear();
    m_state = State::Idle;
    emit stateChanged();
}

void BambuLabAccountLogin::onMessage(const QString& topic, const QByteArray& payload)
{
    if (m_state != State::Connecting || topic != BambuLabApi::reportTopic(m_serial))
        return;
    const QJsonObject message = QJsonDocument::fromJson(payload).object();
    for (const QJsonValue& module : message.value("info").toObject().value("module").toArray()) {
        const QString productName = module.toObject().value("product_name").toString();
        if (!productName.isEmpty()) {
            m_productName = productName;
            break;
        }
    }
    if (!message.contains("print"))
        return;

    const auto discovered = std::ranges::find_if(m_discoveredPrinters, [this](const QVariant& printer) { return printer.toMap().value("serial") == m_serial; });
    const QVariantMap printer = discovered == m_discoveredPrinters.end() ? QVariantMap() : discovered->toMap();
    QString model = printer.value("model").toString();
    if (model.isEmpty())
        model = QString(m_productName).remove("Bambu Lab").trimmed();
    QString name = printer.value("name").toString();
    if (name.isEmpty())
        name = m_productName.isEmpty() ? QString("Bambu Lab %1").arg(m_serial) : m_productName;
    const QString id = AccountStore::instance()->add(
        BambuLabApi::service,
        m_serial,
        name,
        { { "host", m_host }, { "serial", m_serial }, { "model", model } },
        { { "accessCode", m_accessCode } });
    cancel();
    emit accountAdded(id);
}

void BambuLabAccountLogin::fail(const QString& errorString)
{
    m_timeout.stop();
    m_mqtt.disconnectFromBroker();
    m_errorString = errorString;
    m_state = State::Failed;
    emit stateChanged();
}

#include "moc_bambulabaccountlogin.cpp"
