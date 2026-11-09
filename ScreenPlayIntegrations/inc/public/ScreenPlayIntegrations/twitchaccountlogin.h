// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

// Adds a Twitch account with the OAuth device code flow: the user confirms a
// short code on twitch.tv, so no client secret ships and no redirect server is
// needed. Used by Settings ▸ Accounts; widgets only read the stored account.
class TwitchAccountLogin : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString userCode READ userCode NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString verificationUri READ verificationUri NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY stateChanged FINAL)

public:
    enum class State {
        Idle,
        WaitingForUser,
        Failed,
    };
    Q_ENUM(State)

    explicit TwitchAccountLogin(QObject* parent = nullptr);

    State state() const { return m_state; }
    QString userCode() const { return m_userCode; }
    QString verificationUri() const { return m_verificationUri; }
    QString errorString() const { return m_errorString; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void removeAccount(const QString& accountId);

signals:
    void stateChanged();
    void accountAdded(const QString& accountId);

private:
    void pollToken();
    void addAccount(const QString& accessToken, const QString& refreshToken);
    void fail(const QString& errorString);
    void setState(State state);

private:
    QNetworkAccessManager m_network;
    QTimer m_pollTimer;
    QTimer m_expiryTimer;
    State m_state = State::Idle;
    QString m_deviceCode;
    QString m_userCode;
    QString m_verificationUri;
    QString m_errorString;
};
