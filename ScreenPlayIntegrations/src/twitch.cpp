// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "twitch.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsTwitch, "screenplay.integrations.twitch")

namespace {
// Registered as a public client on dev.twitch.tv, so it is not a secret.
constexpr auto clientId = "0uk6ksvhg5qg00smquw6exu4mbeyc4";
constexpr auto scopes = "user:read:follows";
const QUrl deviceUrl { "https://id.twitch.tv/oauth2/device" };
const QUrl tokenUrl { "https://id.twitch.tv/oauth2/token" };
const QUrl validateUrl { "https://id.twitch.tv/oauth2/validate" };
const QUrl revokeUrl { "https://id.twitch.tv/oauth2/revoke" };
constexpr qsizetype maxLoginsPerRequest = 100;

QSettings tokenSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "ScreenPlay", "Twitch");
}
}

Twitch::Twitch(QObject* parent)
    : QObject(parent)
{
    connect(&m_pollTimer, &QTimer::timeout, this, &Twitch::poll);
    connect(&m_deviceTimer, &QTimer::timeout, this, &Twitch::pollDeviceToken);
    m_pollTimer.start(m_tickRate);
    if (adoptStoredTokens())
        validateToken();
}

void Twitch::setChannels(const QStringList& channels)
{
    QStringList logins;
    for (const QString& channel : channels) {
        const QString login = channel.trimmed().toLower();
        if (!login.isEmpty() && !logins.contains(login))
            logins.append(login);
    }
    if (logins.size() > maxLoginsPerRequest) {
        qCWarning(integrationsTwitch) << "Only the first" << maxLoginsPerRequest << "channels are checked";
        logins.resize(maxLoginsPerRequest);
    }
    if (m_channels == logins)
        return;
    m_channels = logins;
    restartBaseline();
    emit channelsChanged();
    refresh();
}

void Twitch::setIncludeFollowed(bool includeFollowed)
{
    if (m_includeFollowed == includeFollowed)
        return;
    m_includeFollowed = includeFollowed;
    restartBaseline();
    emit includeFollowedChanged();
    refresh();
}

void Twitch::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    m_tickRate = tickRate;
    m_pollTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

void Twitch::login()
{
    if (m_loginState != LoginState::LoggedOut)
        return;
    QUrlQuery form;
    form.addQueryItem("client_id", clientId);
    form.addQueryItem("scopes", scopes);
    post(deviceUrl, form, [this](int status, const QJsonObject& json) {
        if (status != 200) {
            qCWarning(integrationsTwitch) << "Device code request failed:" << status << json;
            setErrorString(json.value("message").toString("Could not reach Twitch"));
            return;
        }
        m_deviceCode = json.value("device_code").toString();
        m_userCode = json.value("user_code").toString();
        m_verificationUri = json.value("verification_uri").toString();
        setErrorString({ });
        m_deviceTimer.start(std::max(1, json.value("interval").toInt(5)) * 1000);
        QTimer::singleShot(json.value("expires_in").toInt(1800) * 1000, this, [this, deviceCode = m_deviceCode]() {
            if (m_loginState != LoginState::WaitingForUser || m_deviceCode != deviceCode)
                return;
            m_deviceTimer.stop();
            setErrorString("The login code expired");
            setLoginState(LoginState::LoggedOut);
        });
        setLoginState(LoginState::WaitingForUser);
    });
}

void Twitch::logout()
{
    m_deviceTimer.stop();
    if (!m_accessToken.isEmpty()) {
        QUrlQuery form;
        form.addQueryItem("client_id", clientId);
        form.addQueryItem("token", m_accessToken);
        post(revokeUrl, form, [](int status, const QJsonObject& json) {
            if (status != 200)
                qCWarning(integrationsTwitch) << "Token revoke failed:" << status << json;
        });
    }
    tokenSettings().clear();
    m_accessToken.clear();
    m_refreshToken.clear();
    m_userId.clear();
    m_userLogin.clear();
    setLoginState(LoginState::LoggedOut);
    m_firstPollDone = false;
    apply({ });
}

void Twitch::refresh()
{
    if (m_loginState == LoginState::LoggedIn)
        poll();
}

void Twitch::get(const QUrl& url, JsonHandler handler)
{
    QNetworkRequest request(url);
    request.setRawHeader("Client-Id", clientId);
    // The validate endpoint wants "OAuth", Helix wants "Bearer".
    const QByteArray scheme = url.host() == validateUrl.host() ? "OAuth " : "Bearer ";
    request.setRawHeader("Authorization", scheme + m_accessToken.toUtf8());
    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, handler = std::move(handler)]() { finish(reply, handler); });
}

void Twitch::post(const QUrl& url, const QUrlQuery& form, JsonHandler handler)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    QNetworkReply* reply = m_network.post(request, form.toString(QUrl::FullyEncoded).toUtf8());
    connect(reply, &QNetworkReply::finished, this, [this, reply, handler = std::move(handler)]() { finish(reply, handler); });
}

void Twitch::finish(QNetworkReply* reply, const JsonHandler& handler)
{
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 0)
        qCWarning(integrationsTwitch) << reply->url().toString(QUrl::RemoveQuery) << reply->errorString();
    handler(status, QJsonDocument::fromJson(reply->readAll()).object());
}

void Twitch::pollDeviceToken()
{
    QUrlQuery form;
    form.addQueryItem("client_id", clientId);
    form.addQueryItem("scopes", scopes);
    form.addQueryItem("device_code", m_deviceCode);
    form.addQueryItem("grant_type", "urn:ietf:params:oauth:grant-type:device_code");
    post(tokenUrl, form, [this, deviceCode = m_deviceCode](int status, const QJsonObject& json) {
        if (m_loginState != LoginState::WaitingForUser || m_deviceCode != deviceCode)
            return;
        if (status == 200) {
            m_deviceTimer.stop();
            storeTokens(json);
            validateToken();
            return;
        }
        const QString message = json.value("message").toString();
        if (status == 0 || message == "authorization_pending")
            return;
        if (message == "slow_down") {
            m_deviceTimer.setInterval(m_deviceTimer.interval() + 5000);
            return;
        }
        qCWarning(integrationsTwitch) << "Device login failed:" << status << json;
        m_deviceTimer.stop();
        setErrorString(message.isEmpty() ? "Login failed" : message);
        setLoginState(LoginState::LoggedOut);
    });
}

void Twitch::refreshAccessToken()
{
    if (m_refreshing)
        return;
    // Every widget process shares one token, and a refresh token is single
    // use: if another process already refreshed, take its result instead of
    // spending our stale refresh token and logging everyone out.
    if (adoptStoredTokens()) {
        validateToken();
        return;
    }
    if (m_refreshToken.isEmpty()) {
        logout();
        return;
    }
    m_refreshing = true;
    QUrlQuery form;
    form.addQueryItem("client_id", clientId);
    form.addQueryItem("grant_type", "refresh_token");
    form.addQueryItem("refresh_token", m_refreshToken);
    post(tokenUrl, form, [this](int status, const QJsonObject& json) {
        m_refreshing = false;
        if (status == 200) {
            storeTokens(json);
            validateToken();
            return;
        }
        if (status == 0)
            return;
        qCWarning(integrationsTwitch) << "Token refresh failed, logging out:" << status << json;
        setErrorString("Twitch login expired");
        logout();
    });
}

void Twitch::validateToken()
{
    get(validateUrl, [this, token = m_accessToken](int status, const QJsonObject& json) {
        if (token != m_accessToken)
            return;
        if (status == 401) {
            refreshAccessToken();
            return;
        }
        if (status != 200) {
            qCWarning(integrationsTwitch) << "Token validation failed:" << status << json;
            return;
        }
        m_userId = json.value("user_id").toString();
        m_userLogin = json.value("login").toString();
        setErrorString({ });
        setLoginState(LoginState::LoggedIn);
        poll();
    });
}

void Twitch::storeTokens(const QJsonObject& json)
{
    m_accessToken = json.value("access_token").toString();
    m_refreshToken = json.value("refresh_token").toString();
    QSettings settings = tokenSettings();
    settings.setValue("accessToken", m_accessToken);
    settings.setValue("refreshToken", m_refreshToken);
}

bool Twitch::adoptStoredTokens()
{
    const QSettings settings = tokenSettings();
    const QString accessToken = settings.value("accessToken").toString();
    if (accessToken.isEmpty() || accessToken == m_accessToken)
        return false;
    m_accessToken = accessToken;
    m_refreshToken = settings.value("refreshToken").toString();
    return true;
}

void Twitch::setLoginState(LoginState state)
{
    if (state != LoginState::WaitingForUser) {
        m_deviceCode.clear();
        m_userCode.clear();
        m_verificationUri.clear();
    }
    m_loginState = state;
    emit loginStateChanged();
}

void Twitch::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

// A channel that was already live when it was added is not news either. The
// version check keeps a poll that was sent before the change, and so does not
// cover the new channels, from becoming the baseline.
void Twitch::restartBaseline()
{
    m_firstPollDone = false;
    ++m_settingsVersion;
}

void Twitch::poll()
{
    if (m_loginState == LoginState::LoggedOut) {
        // Another widget process may have finished a login in the meantime.
        if (adoptStoredTokens())
            validateToken();
        return;
    }
    if (m_loginState != LoginState::LoggedIn || m_pendingRequests > 0 || m_refreshing)
        return;

    QList<QUrl> urls;
    if (!m_channels.isEmpty()) {
        QUrlQuery query;
        for (const QString& login : std::as_const(m_channels))
            query.addQueryItem("user_login", login);
        QUrl url("https://api.twitch.tv/helix/streams");
        url.setQuery(query);
        urls.append(url);
    }
    if (m_includeFollowed && !m_userId.isEmpty()) {
        QUrl url("https://api.twitch.tv/helix/streams/followed");
        url.setQuery(QUrlQuery { { "user_id", m_userId }, { "first", "100" } });
        urls.append(url);
    }
    m_polledSettingsVersion = m_settingsVersion;
    if (urls.isEmpty()) {
        apply({ });
        return;
    }

    m_pendingStreams.clear();
    m_pollFailed = false;
    m_pendingRequests = urls.size();
    for (const QUrl& url : std::as_const(urls))
        get(url, [this](int status, const QJsonObject& json) { collectStreams(status, json); });
}

void Twitch::collectStreams(int status, const QJsonObject& json)
{
    if (status == 401) {
        m_pollFailed = true;
        refreshAccessToken();
    } else if (status != 200) {
        qCWarning(integrationsTwitch) << "Stream request failed:" << status << json;
        m_pollFailed = true;
    } else {
        for (const QJsonValue& value : json.value("data").toArray()) {
            QVariantMap stream = value.toObject().toVariantMap();
            QString thumbnail = stream.value("thumbnail_url").toString();
            thumbnail.replace("{width}", "320").replace("{height}", "180");
            stream.insert("thumbnail_url", thumbnail);
            m_pendingStreams.insert(stream.value("user_login").toString(), stream);
        }
    }
    if (--m_pendingRequests > 0)
        return;
    // A failed request would make every channel it covers look offline.
    if (!m_pollFailed && m_loginState == LoginState::LoggedIn)
        apply(m_pendingStreams.values());
}

void Twitch::apply(QList<QVariantMap> streams)
{
    std::ranges::sort(streams, [](const QVariantMap& a, const QVariantMap& b) {
        return a.value("viewer_count").toInt() > b.value("viewer_count").toInt();
    });

    QSet<QString> logins;
    QVariantList liveStreams;
    for (const QVariantMap& stream : std::as_const(streams)) {
        const QString login = stream.value("user_login").toString();
        logins.insert(login);
        liveStreams.append(stream);
        // Channels already live when the widget starts are not news.
        if (m_firstPollDone && !m_liveLogins.contains(login))
            emit wentLive(login, stream.value("user_name").toString(), stream.value("title").toString());
    }
    if (m_firstPollDone) {
        for (const QString& login : std::as_const(m_liveLogins)) {
            if (!logins.contains(login))
                emit wentOffline(login);
        }
    }
    m_firstPollDone = m_loginState == LoginState::LoggedIn && m_polledSettingsVersion == m_settingsVersion;
    m_liveLogins = logins;
    if (m_liveStreams == liveStreams)
        return;
    m_liveStreams = liveStreams;
    emit liveStreamsChanged();
}

#include "moc_twitch.cpp"
