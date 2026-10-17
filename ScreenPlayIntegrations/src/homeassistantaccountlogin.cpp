// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "homeassistantaccountlogin.h"
#include "accountstore.h"
#include "homeassistantapi.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(integrationsHomeAssistantLogin, "screenplay.integrations.homeassistant.login")

HomeAssistantAccountLogin::HomeAssistantAccountLogin(QObject* parent)
    : QObject(parent)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(15000);
    connect(&m_timeout, &QTimer::timeout, this, [this]() { fail("Home Assistant did not answer"); });
    connect(&m_socket, &QWebSocket::textMessageReceived, this, &HomeAssistantAccountLogin::onTextMessage);
    connect(&m_socket, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        if (m_state != State::Connecting)
            return;
        qCWarning(integrationsHomeAssistantLogin) << error << m_socket.errorString();
        fail(m_socket.errorString());
    });
}

void HomeAssistantAccountLogin::add(const QString& serverUrl, const QString& accessToken)
{
    m_serverUrl = serverUrl.trimmed();
    m_accessToken = accessToken.trimmed();
    if (m_serverUrl.isEmpty() || HomeAssistantApi::websocketUrl(m_serverUrl).host().isEmpty()) {
        fail("Enter the address of your Home Assistant server");
        return;
    }
    if (m_accessToken.isEmpty()) {
        fail("Enter a long-lived access token");
        return;
    }
    m_socket.abort();
    m_errorString.clear();
    m_state = State::Connecting;
    emit stateChanged();
    m_timeout.start();
    m_socket.open(HomeAssistantApi::websocketUrl(m_serverUrl));
}

void HomeAssistantAccountLogin::cancel()
{
    m_timeout.stop();
    m_socket.abort();
    m_accessToken.clear();
    m_errorString.clear();
    m_state = State::Idle;
    emit stateChanged();
}

void HomeAssistantAccountLogin::onTextMessage(const QString& text)
{
    const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = message.value("type").toString();
    const auto send = [this](const QJsonObject& reply) {
        m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(reply).toJson(QJsonDocument::Compact)));
    };
    if (type == "auth_required") {
        send({ { "type", "auth" }, { "access_token", m_accessToken } });
    } else if (type == "auth_invalid") {
        fail("Home Assistant did not accept the access token");
    } else if (type == "auth_ok") {
        send({ { "id", 1 }, { "type", "get_config" } });
    } else if (type == "result" && message.value("id").toInt() == 1) {
        const QUrl url = HomeAssistantApi::websocketUrl(m_serverUrl);
        const QString host = url.port() > 0 ? QString("%1:%2").arg(url.host()).arg(url.port()) : url.host();
        const QString locationName = message.value("result").toObject().value("location_name").toString();
        const QString id = AccountStore::instance()->add(
            HomeAssistantApi::service,
            url.toString(),
            locationName.isEmpty() ? host : QString("%1 (%2)").arg(locationName, host),
            { { "serverUrl", m_serverUrl } },
            { { "accessToken", m_accessToken } });
        cancel();
        emit accountAdded(id);
    }
}

void HomeAssistantAccountLogin::fail(const QString& errorString)
{
    m_timeout.stop();
    m_socket.abort();
    m_errorString = errorString;
    m_state = State::Failed;
    emit stateChanged();
}

#include "moc_homeassistantaccountlogin.cpp"
