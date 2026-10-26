// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "accountstore.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QPointer>
#include <QUuid>

#include <qtkeychain/keychain.h>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsAccounts, "screenplay.integrations.accounts")

namespace {
QString scope()
{
    return qEnvironmentVariable(AccountStore::scopeVariable);
}
}

AccountStore::AccountStore(QObject* parent)
    : QObject(parent)
{
    load();
    // Accounts are added in the app while widgets in other processes are
    // waiting for one.
    m_watchTimer.setInterval(3000);
    connect(&m_watchTimer, &QTimer::timeout, this, &AccountStore::reloadIfChanged);
    m_watchTimer.start();
}

AccountStore* AccountStore::instance()
{
    static AccountStore* store = new AccountStore(QCoreApplication::instance());
    return store;
}

AccountStore* AccountStore::create(QQmlEngine*, QJSEngine*)
{
    AccountStore* store = instance();
    QJSEngine::setObjectOwnership(store, QJSEngine::CppOwnership);
    return store;
}

QSettings AccountStore::settings() const
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "ScreenPlay", "Accounts" + scope());
}

QString AccountStore::keychainService() const
{
    return "ScreenPlay" + scope();
}

QVariantList AccountStore::accounts() const
{
    QVariantList accounts;
    for (const QVariantMap& account : m_accounts)
        accounts.append(account);
    return accounts;
}

QVariantList AccountStore::accountsFor(const QString& service) const
{
    QVariantList accounts;
    for (const QVariantMap& account : m_accounts) {
        if (account.value("service").toString() == service)
            accounts.append(account);
    }
    return accounts;
}

QString AccountStore::resolve(const QString& service, const QString& accountId) const
{
    const auto matches = [&service](const QVariantMap& account) { return account.value("service").toString() == service; };
    if (!accountId.isEmpty()) {
        const auto it = std::ranges::find_if(m_accounts, [&](const QVariantMap& account) {
            return matches(account) && account.value("id").toString() == accountId;
        });
        return it == m_accounts.end() ? QString() : accountId;
    }
    if (std::ranges::count_if(m_accounts, matches) != 1)
        return { };
    return std::ranges::find_if(m_accounts, matches)->value("id").toString();
}

QVariantMap AccountStore::account(const QString& accountId) const
{
    const auto it = std::ranges::find_if(m_accounts, [&accountId](const QVariantMap& account) { return account.value("id").toString() == accountId; });
    return it == m_accounts.end() ? QVariantMap() : *it;
}

QString AccountStore::add(const QString& service, const QString& key, const QString& name, const QVariantMap& details, const QJsonObject& secret)
{
    // Logging in again with the same account updates it instead of listing it
    // twice, and keeps its id so the widgets using it stay connected.
    auto it = std::ranges::find_if(m_accounts, [&](const QVariantMap& account) {
        return account.value("service").toString() == service && account.value("key").toString() == key;
    });
    QString id;
    if (it != m_accounts.end()) {
        id = it->value("id").toString();
        it->insert("name", name);
        it->insert("details", details);
    } else {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_accounts.append({ { "id", id }, { "service", service }, { "key", key }, { "name", name }, { "details", details } });
    }
    writeSecret(id, secret);
    save();
    emit accountsChanged();
    return id;
}

void AccountStore::remove(const QString& accountId)
{
    const qsizetype removed = m_accounts.removeIf([&accountId](const QVariantMap& account) { return account.value("id").toString() == accountId; });
    if (removed == 0) {
        qCWarning(integrationsAccounts) << "No account" << accountId;
        return;
    }
    auto* job = new QKeychain::DeletePasswordJob(keychainService());
    job->setKey(accountId);
    job->setInsecureFallback(true);
    connect(job, &QKeychain::Job::finished, this, [](QKeychain::Job* job) {
        if (job->error() != QKeychain::NoError && job->error() != QKeychain::EntryNotFound)
            qCWarning(integrationsAccounts) << "Could not delete the account's tokens:" << job->errorString();
    });
    job->start();
    save();
    emit accountsChanged();
}

void AccountStore::readSecret(const QString& accountId, QObject* context, std::function<void(std::optional<QJsonObject>)> handler)
{
    auto* job = new QKeychain::ReadPasswordJob(keychainService());
    job->setKey(accountId);
    job->setInsecureFallback(true);
    connect(job, &QKeychain::Job::finished, context, [handler = std::move(handler)](QKeychain::Job* job) {
        if (job->error() != QKeychain::NoError) {
            qCWarning(integrationsAccounts) << "Could not read the account's tokens:" << job->errorString();
            handler(std::nullopt);
            return;
        }
        const QString text = static_cast<QKeychain::ReadPasswordJob*>(job)->textData();
        handler(QJsonDocument::fromJson(text.toUtf8()).object());
    });
    job->start();
}

/*!
    \brief Replaces the details of \a accountId with \a details, keeping its
           id.
*/
void AccountStore::setDetails(const QString& accountId, const QVariantMap& details)
{
    const auto it = std::ranges::find_if(m_accounts, [&accountId](const QVariantMap& account) { return account.value("id").toString() == accountId; });
    if (it == m_accounts.end()) {
        qCWarning(integrationsAccounts) << "No account" << accountId;
        return;
    }
    it->insert("details", details);
    save();
    emit accountsChanged();
}

/*!
    \brief Stores \a secret of \a accountId in the password store.

    \a written runs once it is stored, or failed to be.
*/
void AccountStore::writeSecret(const QString& accountId, const QJsonObject& secret, std::function<void()> written)
{
    auto* job = new QKeychain::WritePasswordJob(keychainService());
    job->setKey(accountId);
    job->setInsecureFallback(true);
    job->setTextData(QString::fromUtf8(QJsonDocument(secret).toJson(QJsonDocument::Compact)));
    connect(job, &QKeychain::Job::finished, this, [written = std::move(written)](QKeychain::Job* job) {
        if (job->error() != QKeychain::NoError)
            qCWarning(integrationsAccounts) << "Could not store the account's tokens:" << job->errorString();
        if (written)
            written();
    });
    job->start();
}

void AccountStore::load()
{
    QSettings store = settings();
    store.sync();
    QList<QVariantMap> accounts;
    const int count = store.beginReadArray("accounts");
    for (int i = 0; i < count; ++i) {
        store.setArrayIndex(i);
        accounts.append({
            { "id", store.value("id").toString() },
            { "service", store.value("service").toString() },
            { "key", store.value("key").toString() },
            { "name", store.value("name").toString() },
            { "details", QJsonDocument::fromJson(store.value("details").toByteArray()).object().toVariantMap() },
        });
    }
    store.endArray();
    m_accounts = accounts;
    m_loadedModified = QFileInfo(store.fileName()).lastModified();
}

void AccountStore::save()
{
    QSettings store = settings();
    store.remove("accounts");
    store.beginWriteArray("accounts", static_cast<int>(m_accounts.size()));
    for (int i = 0; i < m_accounts.size(); ++i) {
        const QVariantMap& account = m_accounts.at(i);
        store.setArrayIndex(i);
        store.setValue("id", account.value("id"));
        store.setValue("service", account.value("service"));
        store.setValue("key", account.value("key"));
        store.setValue("name", account.value("name"));
        store.setValue("details", QJsonDocument(QJsonObject::fromVariantMap(account.value("details").toMap())).toJson(QJsonDocument::Compact));
    }
    store.endArray();
    store.sync();
    m_loadedModified = QFileInfo(store.fileName()).lastModified();
}

void AccountStore::reloadIfChanged()
{
    const QDateTime modified = QFileInfo(settings().fileName()).lastModified();
    if (modified == m_loadedModified)
        return;
    const QList<QVariantMap> before = m_accounts;
    load();
    if (m_accounts != before)
        emit accountsChanged();
}

#include "moc_accountstore.cpp"
