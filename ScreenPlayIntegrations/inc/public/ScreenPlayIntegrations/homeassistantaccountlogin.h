// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QWebSocket>

// Adds a Home Assistant server as an account: it logs in once with the address
// and a long-lived access token, and stores them only if the server accepts
// them. The account is named after the server's own name.
class HomeAssistantAccountLogin : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY stateChanged FINAL)

public:
    enum class State {
        Idle,
        Connecting,
        Failed,
    };
    Q_ENUM(State)

    explicit HomeAssistantAccountLogin(QObject* parent = nullptr);

    State state() const { return m_state; }
    QString errorString() const { return m_errorString; }

    Q_INVOKABLE void add(const QString& serverUrl, const QString& accessToken);
    Q_INVOKABLE void cancel();

signals:
    void stateChanged();
    void accountAdded(const QString& accountId);

private:
    void onTextMessage(const QString& text);
    void fail(const QString& errorString);

private:
    QWebSocket m_socket;
    QTimer m_timeout;
    State m_state = State::Idle;
    QString m_serverUrl;
    QString m_accessToken;
    QString m_errorString;
};
