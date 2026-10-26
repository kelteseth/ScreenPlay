// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QSettings>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <optional>

// The accounts for online services (Twitch, Home Assistant), shared by the app
// and every widget process. The list lives in an ini file; the tokens of each
// account go to the operating system's password store under its id.
//
// A widget names the account it uses, or leaves it empty: resolve() then picks
// the only account of that service, and nothing when there are several, since
// guessing would show the wrong account's data.
class AccountStore : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QVariantList accounts READ accounts NOTIFY accountsChanged FINAL)

public:
    // Set by an --isolated-appdata run and inherited by its widget processes,
    // so tests never read or write the user's accounts.
    static constexpr const char* scopeVariable = "SCREENPLAY_ACCOUNTS_SCOPE";

    static AccountStore* instance();
    static AccountStore* create(QQmlEngine*, QJSEngine*);

    QVariantList accounts() const;
    Q_INVOKABLE QVariantList accountsFor(const QString& service) const;
    Q_INVOKABLE QString resolve(const QString& service, const QString& accountId) const;
    Q_INVOKABLE QVariantMap account(const QString& accountId) const;
    Q_INVOKABLE void remove(const QString& accountId);

    // Adds an account, or updates the one of the same service with the same
    // key (the Twitch user id, the Home Assistant address). Returns its id.
    QString add(const QString& service, const QString& key, const QString& name, const QVariantMap& details, const QJsonObject& secret);
    void setDetails(const QString& accountId, const QVariantMap& details);
    void readSecret(const QString& accountId, QObject* context, std::function<void(std::optional<QJsonObject>)> handler);
    void writeSecret(const QString& accountId, const QJsonObject& secret, std::function<void()> written = { });

signals:
    void accountsChanged();

private:
    explicit AccountStore(QObject* parent = nullptr);
    QSettings settings() const;
    QString keychainService() const;
    void load();
    void save();
    void reloadIfChanged();

private:
    QList<QVariantMap> m_accounts;
    QDateTime m_loadedModified;
    QTimer m_watchTimer;
};
