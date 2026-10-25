// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QQmlEngine>

#include "tr064client.h"

// Adds a FRITZ!Box as an account: it logs in once over TR-064 with the
// address, user name and password, and stores them only if the box accepts
// them. The account is named after the box's model.
class FritzBoxAccountLogin : public QObject {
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

    explicit FritzBoxAccountLogin(QObject* parent = nullptr);

    State state() const { return m_state; }
    QString errorString() const { return m_errorString; }

    Q_INVOKABLE void add(const QString& host, const QString& username, const QString& password);
    Q_INVOKABLE void cancel();

signals:
    void stateChanged();
    void accountAdded(const QString& accountId);

private:
    void fail(const QString& errorString);

private:
    Tr064Client m_tr064;
    State m_state = State::Idle;
    QString m_errorString;
};
