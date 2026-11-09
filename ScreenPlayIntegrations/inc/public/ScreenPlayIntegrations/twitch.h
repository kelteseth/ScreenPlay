// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

// Which Twitch channels are live: the ones named in channels plus, with
// includeFollowed, every channel the account follows. The account comes from
// AccountStore (Settings ▸ Accounts in ScreenPlay); this class never logs in.
class Twitch : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QString accountId READ accountId WRITE setAccountId NOTIFY accountIdChanged FINAL)
    Q_PROPERTY(LoginState loginState READ loginState NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString userLogin READ userLogin NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    Q_PROPERTY(QStringList channels READ channels WRITE setChannels NOTIFY channelsChanged FINAL)
    Q_PROPERTY(bool includeFollowed READ includeFollowed WRITE setIncludeFollowed NOTIFY includeFollowedChanged FINAL)
    Q_PROPERTY(QVariantList liveStreams READ liveStreams NOTIFY liveStreamsChanged FINAL)
    Q_PROPERTY(int tickRate READ tickRate WRITE setTickRate NOTIFY tickRateChanged FINAL)

public:
    enum class LoginState {
        // No account, or several and none picked in the widget's settings.
        NoAccount,
        LoggingIn,
        LoggedIn,
    };
    Q_ENUM(LoginState)

    explicit Twitch(QObject* parent = nullptr);

    QString accountId() const { return m_accountId; }
    LoginState loginState() const { return m_loginState; }
    QString userLogin() const { return m_userLogin; }
    QString errorString() const { return m_errorString; }
    QStringList channels() const { return m_channels; }
    bool includeFollowed() const { return m_includeFollowed; }
    QVariantList liveStreams() const { return m_liveStreams; }
    int tickRate() const { return m_tickRate; }

    void setAccountId(const QString& accountId);
    void setChannels(const QStringList& channels);
    void setIncludeFollowed(bool includeFollowed);
    void setTickRate(int tickRate);

    Q_INVOKABLE void refresh();

signals:
    void accountIdChanged();
    void loginStateChanged();
    void errorStringChanged();
    void channelsChanged();
    void includeFollowedChanged();
    void liveStreamsChanged();
    void tickRateChanged(int tickRate);
    void wentLive(const QString& login, const QString& displayName, const QString& title);
    void wentOffline(const QString& login);

private:
    void useAccount();
    void refreshAccessToken();
    void validateToken();
    void setLoginState(LoginState state);
    void setErrorString(const QString& errorString);
    void restartBaseline();
    void poll();
    void collectStreams(int status, const QJsonObject& json);
    void apply(QList<QVariantMap> streams);

private:
    QNetworkAccessManager m_network;
    QTimer m_pollTimer;
    QString m_accountId;
    QString m_resolvedAccount;
    LoginState m_loginState = LoginState::NoAccount;
    QString m_accessToken;
    QString m_refreshToken;
    QString m_userId;
    QString m_userLogin;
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
