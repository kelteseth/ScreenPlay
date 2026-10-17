// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QUrlQuery>
#include <QVariantList>

#include <functional>

class QNetworkReply;

// Which Twitch channels are live: the ones named in channels plus, with
// includeFollowed, every channel the logged-in user follows. Logs in with the
// OAuth device code flow, so no client secret ships and no redirect server is
// needed. The token is shared by every widget process through QSettings.
class Twitch : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(LoginState loginState READ loginState NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString userLogin READ userLogin NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString verificationUri READ verificationUri NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString userCode READ userCode NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    Q_PROPERTY(QStringList channels READ channels WRITE setChannels NOTIFY channelsChanged FINAL)
    Q_PROPERTY(bool includeFollowed READ includeFollowed WRITE setIncludeFollowed NOTIFY includeFollowedChanged FINAL)
    Q_PROPERTY(QVariantList liveStreams READ liveStreams NOTIFY liveStreamsChanged FINAL)
    Q_PROPERTY(int tickRate READ tickRate WRITE setTickRate NOTIFY tickRateChanged FINAL)

public:
    enum class LoginState {
        LoggedOut,
        WaitingForUser,
        LoggedIn,
    };
    Q_ENUM(LoginState)

    explicit Twitch(QObject* parent = nullptr);

    LoginState loginState() const { return m_loginState; }
    QString userLogin() const { return m_userLogin; }
    QString verificationUri() const { return m_verificationUri; }
    QString userCode() const { return m_userCode; }
    QString errorString() const { return m_errorString; }
    QStringList channels() const { return m_channels; }
    bool includeFollowed() const { return m_includeFollowed; }
    QVariantList liveStreams() const { return m_liveStreams; }
    int tickRate() const { return m_tickRate; }

    void setChannels(const QStringList& channels);
    void setIncludeFollowed(bool includeFollowed);
    void setTickRate(int tickRate);

    Q_INVOKABLE void login();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void refresh();

signals:
    void loginStateChanged();
    void errorStringChanged();
    void channelsChanged();
    void includeFollowedChanged();
    void liveStreamsChanged();
    void tickRateChanged(int tickRate);
    void wentLive(const QString& login, const QString& displayName, const QString& title);
    void wentOffline(const QString& login);

private:
    using JsonHandler = std::function<void(int status, const QJsonObject& json)>;

    void get(const QUrl& url, JsonHandler handler);
    void post(const QUrl& url, const QUrlQuery& form, JsonHandler handler);
    void finish(QNetworkReply* reply, const JsonHandler& handler);

    void pollDeviceToken();
    void refreshAccessToken();
    void validateToken();
    void storeTokens(const QJsonObject& json);
    bool adoptStoredTokens();
    void setLoginState(LoginState state);
    void setErrorString(const QString& errorString);
    void restartBaseline();
    void poll();
    void collectStreams(int status, const QJsonObject& json);
    void apply(QList<QVariantMap> streams);

private:
    QNetworkAccessManager m_network;
    QTimer m_pollTimer;
    QTimer m_deviceTimer;
    LoginState m_loginState = LoginState::LoggedOut;
    QString m_accessToken;
    QString m_refreshToken;
    QString m_userId;
    QString m_userLogin;
    QString m_deviceCode;
    QString m_userCode;
    QString m_verificationUri;
    QString m_errorString;
    QStringList m_channels;
    bool m_includeFollowed = true;
    int m_tickRate = 60000;
    bool m_refreshing = false;
    int m_pendingRequests = 0;
    bool m_pollFailed = false;
    QHash<QString, QVariantMap> m_pendingStreams;
    QVariantList m_liveStreams;
    QSet<QString> m_liveLogins;
    bool m_firstPollDone = false;
    quint32 m_settingsVersion = 0;
    quint32 m_polledSettingsVersion = 0;
};
