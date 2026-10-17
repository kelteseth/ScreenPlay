// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "twitch.h"
#include "accountstore.h"
#include "twitchapi.h"

#include <QJsonArray>
#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsTwitch, "screenplay.integrations.twitch")

namespace {
constexpr qsizetype maxLoginsPerRequest = 100;
}

Twitch::Twitch(QObject* parent)
    : QObject(parent)
{
    connect(&m_pollTimer, &QTimer::timeout, this, &Twitch::poll);
    connect(AccountStore::instance(), &AccountStore::accountsChanged, this, &Twitch::useAccount);
    m_pollTimer.start(m_tickRate);
    useAccount();
}

void Twitch::setAccountId(const QString& accountId)
{
    if (m_accountId == accountId)
        return;
    m_accountId = accountId;
    emit accountIdChanged();
    useAccount();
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

void Twitch::refresh()
{
    if (m_loginState == LoginState::LoggedIn)
        poll();
}

// Picks up the account named in the widget's settings, or the only one there
// is, and follows it when accounts are added or removed in ScreenPlay.
void Twitch::useAccount()
{
    const QString resolved = AccountStore::instance()->resolve(TwitchApi::service, m_accountId);
    // An expired login keeps its account id, so logging in again with the same
    // account has to be picked up as well.
    if (resolved == m_resolvedAccount && m_loginState != LoginState::NoAccount)
        return;
    m_resolvedAccount = resolved;
    m_accessToken.clear();
    m_refreshToken.clear();
    m_userId.clear();
    m_userLogin.clear();
    restartBaseline();
    setErrorString({ });
    if (resolved.isEmpty()) {
        setLoginState(LoginState::NoAccount);
        apply({ });
        return;
    }
    setLoginState(LoginState::LoggingIn);
    AccountStore::instance()->readSecret(resolved, this, [this, resolved](std::optional<QJsonObject> secret) {
        if (resolved != m_resolvedAccount)
            return;
        if (!secret) {
            setErrorString("Could not read the Twitch login");
            setLoginState(LoginState::NoAccount);
            return;
        }
        m_accessToken = secret->value("accessToken").toString();
        m_refreshToken = secret->value("refreshToken").toString();
        validateToken();
    });
}

// Every widget process shares the account's token, and a refresh token is
// single use: if another process already refreshed, take its result instead of
// spending our stale refresh token and logging everyone out.
void Twitch::refreshAccessToken()
{
    if (m_refreshing || m_resolvedAccount.isEmpty())
        return;
    m_refreshing = true;
    const QString account = m_resolvedAccount;
    AccountStore::instance()->readSecret(account, this, [this, account](std::optional<QJsonObject> secret) {
        if (account != m_resolvedAccount) {
            m_refreshing = false;
            return;
        }
        if (secret && secret->value("accessToken").toString() != m_accessToken) {
            m_refreshing = false;
            m_accessToken = secret->value("accessToken").toString();
            m_refreshToken = secret->value("refreshToken").toString();
            validateToken();
            return;
        }
        QUrlQuery form;
        form.addQueryItem("client_id", TwitchApi::clientId);
        form.addQueryItem("grant_type", "refresh_token");
        form.addQueryItem("refresh_token", m_refreshToken);
        TwitchApi::post(m_network, this, TwitchApi::tokenUrl, form, [this, account](int status, const QJsonObject& json) {
            m_refreshing = false;
            if (account != m_resolvedAccount)
                return;
            if (status == 200) {
                m_accessToken = json.value("access_token").toString();
                m_refreshToken = json.value("refresh_token").toString();
                AccountStore::instance()->writeSecret(account, { { "accessToken", m_accessToken }, { "refreshToken", m_refreshToken } });
                validateToken();
                return;
            }
            if (status == 0)
                return;
            qCWarning(integrationsTwitch) << "Token refresh failed:" << status << json;
            setErrorString("The Twitch login expired. Log in again in ScreenPlay ▸ Settings ▸ Accounts.");
            setLoginState(LoginState::NoAccount);
            apply({ });
        });
    });
}

void Twitch::validateToken()
{
    TwitchApi::get(m_network, this, TwitchApi::validateUrl, m_accessToken, [this, token = m_accessToken](int status, const QJsonObject& json) {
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

void Twitch::setLoginState(LoginState state)
{
    if (m_loginState == state)
        return;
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
        TwitchApi::get(m_network, this, url, m_accessToken, [this](int status, const QJsonObject& json) { collectStreams(status, json); });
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
