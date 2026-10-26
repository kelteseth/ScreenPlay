// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

#include "tr064client.h"

/*!
    \class FritzBoxAccountLogin
    \inmodule ScreenPlayIntegrations
    \brief Adds a FRITZ!Box as an account, and sets up its IP phone.

    It logs in once over TR-064 with the address, user name and password, and
    stores them only if the box accepts them. The account is named after the
    box's model.

    For the phone widget it lists the IP phones of the box, and stores the one
    picked with its password. The box cannot check that password over TR-064;
    the phone widget says when the box refuses it.
*/
class FritzBoxAccountLogin : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(State state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY stateChanged FINAL)
    // The box's IP phones, see FritzBoxApi::ipPhones().
    Q_PROPERTY(QVariantList phones READ phones NOTIFY phonesChanged FINAL)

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
    QVariantList phones() const { return m_phones; }

    Q_INVOKABLE void add(const QString& host, const QString& username, const QString& password);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void loadPhones(const QString& accountId);
    Q_INVOKABLE void setPhone(const QString& accountId, const QString& username, const QString& password);
    Q_INVOKABLE void removePhone(const QString& accountId);

signals:
    void stateChanged();
    void phonesChanged();
    void accountAdded(const QString& accountId);
    void phonesLoaded();
    void phoneSaved();

private:
    void fail(const QString& errorString);
    void start();
    void store(const QString& key, const QString& name, const QVariantMap& details, const QJsonObject& secret);

private:
    Tr064Client m_tr064;
    QVariantList m_phones;
    State m_state = State::Idle;
    QString m_errorString;
};
