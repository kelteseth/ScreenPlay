// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "bambulab.h"
#include "accountstore.h"
#include "bambulabapi.h"

#include <QJsonDocument>
#include <QLoggingCategory>
#include <QUrl>

Q_LOGGING_CATEGORY(integrationsBambuLab, "screenplay.integrations.bambulab")
// Every report from the printer, off by default:
// QT_LOGGING_RULES="screenplay.integrations.bambulab.traffic.debug=true"
Q_LOGGING_CATEGORY(integrationsBambuLabTraffic, "screenplay.integrations.bambulab.traffic", QtInfoMsg)

BambuLab::BambuLab(QObject* parent)
    : QObject(parent)
{
    connect(&m_mqtt, &MqttClient::connected, this, [this]() {
        setErrorString({ });
        setConnectionState(ConnectionState::Connected);
        m_mqtt.publish(BambuLabApi::requestTopic(m_serial), BambuLabApi::pushAllRequest());
    });
    connect(&m_mqtt, &MqttClient::messageReceived, this, &BambuLab::onMessage);
    connect(&m_mqtt, &MqttClient::errorOccurred, this, &BambuLab::onError);
    connect(AccountStore::instance(), &AccountStore::accountsChanged, this, &BambuLab::useAccount);
    useAccount();
}

void BambuLab::setAccountId(const QString& accountId)
{
    if (m_accountId == accountId)
        return;
    m_accountId = accountId;
    emit accountIdChanged();
    useAccount();
}

// Picks up the account named in the widget's settings, or the only one there
// is, and follows it when accounts are added or removed in ScreenPlay. A
// refused access code keeps its account id, so adding the printer again with
// a new code has to be picked up as well.
void BambuLab::useAccount()
{
    const QString resolved = AccountStore::instance()->resolve(BambuLabApi::service, m_accountId);
    const QVariantMap details = AccountStore::instance()->account(resolved).value("details").toMap();
    const QString host = details.value("host").toString();
    const bool sameAccount = resolved == m_resolvedAccount && host == m_host;
    if (sameAccount && m_connectionState != ConnectionState::NoAccount && m_connectionState != ConnectionState::Disconnected)
        return;
    m_mqtt.disconnectFromBroker();
    clearStatus();
    setErrorString({ });
    m_resolvedAccount = resolved;
    m_host = host;
    m_serial = details.value("serial").toString();
    const QString name = resolved.isEmpty() ? QString() : AccountStore::instance()->account(resolved).value("name").toString();
    const QString model = details.value("model").toString();
    if (m_printerName != name || m_printerModel != model) {
        m_printerName = name;
        m_printerModel = model;
        emit printerChanged();
    }
    if (resolved.isEmpty()) {
        setConnectionState(ConnectionState::NoAccount);
        return;
    }
    setConnectionState(ConnectionState::Connecting);
    AccountStore::instance()->readSecret(resolved, this, [this, resolved](std::optional<QJsonObject> secret) {
        if (resolved != m_resolvedAccount)
            return;
        if (!secret) {
            setErrorString("Could not read the printer's access code");
            setConnectionState(ConnectionState::Disconnected);
            return;
        }
        // The address may carry a port, for a printer behind port forwarding.
        const QUrl url = QUrl::fromUserInput(m_host);
        m_mqtt.subscribe(BambuLabApi::reportTopic(m_serial));
        m_mqtt.connectToBroker({
            .host = url.host(),
            .port = static_cast<quint16>(url.port(BambuLabApi::port)),
            .tls = true,
            // The printer's certificate is self-signed.
            .verifyPeer = false,
            .username = BambuLabApi::username,
            .password = secret->value("accessCode").toString(),
        });
    });
}

void BambuLab::onMessage(const QString& topic, const QByteArray& payload)
{
    qCDebug(integrationsBambuLabTraffic).noquote() << "<<" << topic << payload.left(2000);
    if (topic != BambuLabApi::reportTopic(m_serial))
        return;
    const QJsonObject print = QJsonDocument::fromJson(payload).object().value("print").toObject();
    if (print.isEmpty())
        return;
    BambuLabApi::merge(m_report, print);
    const QVariantMap status = BambuLabApi::status(m_report);
    if (status == m_status)
        return;
    m_status = status;
    emit statusChanged();
}

void BambuLab::onError(MqttClient::Error error, const QString& errorString)
{
    if (error == MqttClient::Error::NotAuthorized) {
        m_mqtt.disconnectFromBroker();
        setErrorString("The printer did not accept the access code. Add it again in ScreenPlay ▸ Settings ▸ Accounts.");
        setConnectionState(ConnectionState::Disconnected);
        return;
    }
    // MqttClient retries on its own; a printer that is switched off is the
    // common case, so its last status would be stale.
    clearStatus();
    setErrorString(errorString.isEmpty() ? QString("Cannot reach the printer at %1").arg(m_host) : errorString);
    setConnectionState(ConnectionState::Connecting);
}

void BambuLab::setConnectionState(ConnectionState state)
{
    if (m_connectionState == state)
        return;
    m_connectionState = state;
    emit connectionStateChanged();
}

void BambuLab::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

void BambuLab::clearStatus()
{
    m_report = { };
    if (m_status.isEmpty())
        return;
    m_status.clear();
    emit statusChanged();
}

#include "moc_bambulab.cpp"
