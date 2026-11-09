// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "twitchaccountlogin.h"
#include "accountstore.h"
#include "twitchapi.h"

#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsTwitchLogin, "screenplay.integrations.twitch.login")

TwitchAccountLogin::TwitchAccountLogin(QObject* parent)
    : QObject(parent)
{
    m_expiryTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &TwitchAccountLogin::pollToken);
    connect(&m_expiryTimer, &QTimer::timeout, this, [this]() { fail("The login code expired"); });
}

void TwitchAccountLogin::start()
{
    if (m_state == State::WaitingForUser)
        return;
    QUrlQuery form;
    form.addQueryItem("client_id", TwitchApi::clientId);
    form.addQueryItem("scopes", TwitchApi::scopes);
    TwitchApi::post(m_network, this, TwitchApi::deviceUrl, form, [this](int status, const QJsonObject& json) {
        if (status != 200) {
            qCWarning(integrationsTwitchLogin) << "Device code request failed:" << status << json;
            fail(json.value("message").toString("Could not reach Twitch"));
            return;
        }
        m_deviceCode = json.value("device_code").toString();
        m_userCode = json.value("user_code").toString();
        m_verificationUri = json.value("verification_uri").toString();
        m_errorString.clear();
        m_pollTimer.start(std::max(1, json.value("interval").toInt(5)) * 1000);
        m_expiryTimer.start(json.value("expires_in").toInt(1800) * 1000);
        setState(State::WaitingForUser);
    });
}

void TwitchAccountLogin::cancel()
{
    m_pollTimer.stop();
    m_expiryTimer.stop();
    m_deviceCode.clear();
    m_userCode.clear();
    m_verificationUri.clear();
    m_errorString.clear();
    setState(State::Idle);
}

// Revokes the account's token on Twitch as well, so it does not stay valid
// after the account is gone from ScreenPlay.
void TwitchAccountLogin::removeAccount(const QString& accountId)
{
    AccountStore::instance()->readSecret(accountId, this, [this, accountId](std::optional<QJsonObject> secret) {
        if (secret && !secret->value("accessToken").toString().isEmpty()) {
            QUrlQuery form;
            form.addQueryItem("client_id", TwitchApi::clientId);
            form.addQueryItem("token", secret->value("accessToken").toString());
            TwitchApi::post(m_network, this, TwitchApi::revokeUrl, form, [](int status, const QJsonObject& json) {
                if (status != 200)
                    qCWarning(integrationsTwitchLogin) << "Token revoke failed:" << status << json;
            });
        }
        AccountStore::instance()->remove(accountId);
    });
}

void TwitchAccountLogin::pollToken()
{
    QUrlQuery form;
    form.addQueryItem("client_id", TwitchApi::clientId);
    form.addQueryItem("scopes", TwitchApi::scopes);
    form.addQueryItem("device_code", m_deviceCode);
    form.addQueryItem("grant_type", "urn:ietf:params:oauth:grant-type:device_code");
    TwitchApi::post(m_network, this, TwitchApi::tokenUrl, form, [this, deviceCode = m_deviceCode](int status, const QJsonObject& json) {
        if (m_state != State::WaitingForUser || m_deviceCode != deviceCode)
            return;
        if (status == 200) {
            m_pollTimer.stop();
            m_expiryTimer.stop();
            addAccount(json.value("access_token").toString(), json.value("refresh_token").toString());
            return;
        }
        const QString message = json.value("message").toString();
        if (status == 0 || message == "authorization_pending")
            return;
        if (message == "slow_down") {
            m_pollTimer.setInterval(m_pollTimer.interval() + 5000);
            return;
        }
        qCWarning(integrationsTwitchLogin) << "Device login failed:" << status << json;
        fail(message.isEmpty() ? "Login failed" : message);
    });
}

// The account is named after the Twitch login, which validate returns along
// with the user id the followed-channels request needs.
void TwitchAccountLogin::addAccount(const QString& accessToken, const QString& refreshToken)
{
    TwitchApi::get(m_network, this, TwitchApi::validateUrl, accessToken, [this, accessToken, refreshToken](int status, const QJsonObject& json) {
        if (status != 200) {
            qCWarning(integrationsTwitchLogin) << "Token validation failed:" << status << json;
            fail("Twitch did not accept the new login");
            return;
        }
        const QString id = AccountStore::instance()->add(
            TwitchApi::service,
            json.value("user_id").toString(),
            json.value("login").toString(),
            { { "userId", json.value("user_id").toString() } },
            { { "accessToken", accessToken }, { "refreshToken", refreshToken } });
        cancel();
        emit accountAdded(id);
    });
}

void TwitchAccountLogin::fail(const QString& errorString)
{
    m_pollTimer.stop();
    m_expiryTimer.stop();
    m_errorString = errorString;
    setState(State::Failed);
    emit stateChanged();
}

void TwitchAccountLogin::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

#include "moc_twitchaccountlogin.cpp"
