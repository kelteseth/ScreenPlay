// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "fritzboxaccountlogin.h"
#include "accountstore.h"
#include "fritzboxapi.h"

#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsFritzBoxLogin, "screenplay.integrations.fritzbox.login")

FritzBoxAccountLogin::FritzBoxAccountLogin(QObject* parent)
    : QObject(parent)
{
}

void FritzBoxAccountLogin::add(const QString& host, const QString& username, const QString& password)
{
    const QString address = host.trimmed();
    const QUrl url = FritzBoxApi::baseUrl(address);
    if (address.isEmpty() || url.host().isEmpty()) {
        fail("Enter the address of your FRITZ!Box");
        return;
    }
    if (password.isEmpty()) {
        fail("Enter the password of the FRITZ!Box user");
        return;
    }
    start();
    m_tr064.setServer(url, username.trimmed(), password);
    const auto& info = FritzBoxApi::deviceInfo;
    m_tr064.call(info.controlPath, info.type, "GetInfo", { }, [this, address, url, username, password](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result) {
            qCWarning(integrationsFritzBoxLogin) << "Login failed:" << result.error().code << result.error().message;
            switch (result.error().kind) {
            case Tr064Client::Error::Kind::Unauthorized:
                fail("The FRITZ!Box did not accept the user name or password");
                break;
            case Tr064Client::Error::Kind::Unreachable:
                fail(QString("No FRITZ!Box answered at %1. Check the address, and that \"Allow access for applications\" is on in the FRITZ!Box under Home Network ▸ Network ▸ Network Settings.").arg(url.host()));
                break;
            default:
                fail(QString("The FRITZ!Box refused the login: %1").arg(result.error().message));
                break;
            }
            return;
        }
        const QString model = result->value("NewModelName").trimmed();
        const QString serial = result->value("NewSerialNumber").trimmed();
        const QString name = model.isEmpty() ? QString("FRITZ!Box (%1)").arg(url.host()) : model;
        store(serial.isEmpty() ? url.toString() : serial, name, { { "host", address }, { "model", model } }, { { "username", username.trimmed() }, { "password", password } });
    });
}

namespace {
constexpr const char* phoneFields[] = { FritzBoxApi::Phone::username, FritzBoxApi::Phone::name, FritzBoxApi::Phone::number, FritzBoxApi::Phone::registrar, FritzBoxApi::Phone::registrarPort };
}

/*!
    \brief Adds the account with \a key, \a name, \a details and \a secret.

    Logging in to a box again keeps its IP phone.
*/
void FritzBoxAccountLogin::store(const QString& key, const QString& name, const QVariantMap& details, const QJsonObject& secret)
{
    const QVariantList existing = AccountStore::instance()->accountsFor(FritzBoxApi::service);
    const auto it = std::ranges::find_if(existing, [&key](const QVariant& account) { return account.toMap().value("key").toString() == key; });
    const QVariantMap oldDetails = it == existing.end() ? QVariantMap() : it->toMap().value("details").toMap();
    if (oldDetails.value(FritzBoxApi::Phone::username).toString().isEmpty()) {
        const QString id = AccountStore::instance()->add(FritzBoxApi::service, key, name, details, secret);
        cancel();
        emit accountAdded(id);
        return;
    }
    AccountStore::instance()->readSecret(it->toMap().value("id").toString(), this, [this, key, name, details, secret, oldDetails](std::optional<QJsonObject> oldSecret) {
        QVariantMap merged = details;
        for (const char* field : phoneFields)
            merged.insert(field, oldDetails.value(field));
        QJsonObject mergedSecret = secret;
        if (oldSecret)
            mergedSecret.insert(FritzBoxApi::Phone::password, oldSecret->value(FritzBoxApi::Phone::password));
        const QString id = AccountStore::instance()->add(FritzBoxApi::service, key, name, merged, mergedSecret);
        cancel();
        emit accountAdded(id);
    });
}

/*!
    \brief Reads the IP phones of the box of \a accountId into phones.

    Without the right to read them the list stays empty, and the user types
    the phone's user name in.
*/
void FritzBoxAccountLogin::loadPhones(const QString& accountId)
{
    const QVariantMap details = AccountStore::instance()->account(accountId).value("details").toMap();
    if (details.isEmpty()) {
        fail("The FRITZ!Box account is gone");
        return;
    }
    start();
    AccountStore::instance()->readSecret(accountId, this, [this, details](std::optional<QJsonObject> secret) {
        if (!secret) {
            fail("Could not read the FRITZ!Box login");
            return;
        }
        m_tr064.setServer(FritzBoxApi::baseUrl(details.value("host").toString()), secret->value("username").toString(), secret->value("password").toString());
        const auto& voip = FritzBoxApi::voip;
        m_tr064.call(voip.controlPath, voip.type, "X_AVM-DE_GetClients", { }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
            if (!result)
                qCWarning(integrationsFritzBoxLogin) << "Cannot list the IP phones:" << result.error().code << result.error().message;
            m_phones = result ? FritzBoxApi::ipPhones(result->value("NewX_AVM-DE_ClientList")) : QVariantList();
            emit phonesChanged();
            cancel();
            emit phonesLoaded();
        });
    });
}

/*!
    \brief Makes this computer the IP phone \a username of the box of
           \a accountId, with its \a password.

    \a username is one of phones, or typed in when that list is empty.
*/
void FritzBoxAccountLogin::setPhone(const QString& accountId, const QString& username, const QString& password)
{
    const QVariantMap account = AccountStore::instance()->account(accountId);
    if (account.isEmpty()) {
        fail("The FRITZ!Box account is gone");
        return;
    }
    const QString user = username.trimmed();
    if (user.isEmpty()) {
        fail("Pick the IP phone this computer should be");
        return;
    }
    if (password.isEmpty()) {
        fail("Enter the password of the IP phone");
        return;
    }
    QVariantMap details = account.value("details").toMap();
    const auto it = std::ranges::find_if(m_phones, [&user](const QVariant& phone) { return phone.toMap().value("username").toString() == user; });
    const QVariantMap phone = it == m_phones.end() ? QVariantMap() : it->toMap();
    details.insert(FritzBoxApi::Phone::username, user);
    details.insert(FritzBoxApi::Phone::name, phone.value("name", user));
    details.insert(FritzBoxApi::Phone::number, phone.value("number"));
    // A phone typed in registers at the box's own address.
    const QString registrar = phone.value("registrar").toString();
    details.insert(FritzBoxApi::Phone::registrar, registrar.isEmpty() ? FritzBoxApi::baseUrl(details.value("host").toString()).host() : registrar);
    details.insert(FritzBoxApi::Phone::registrarPort, phone.value("registrarPort", 5060));
    start();
    AccountStore::instance()->readSecret(accountId, this, [this, accountId, details, password](std::optional<QJsonObject> secret) {
        if (!secret) {
            fail("Could not read the FRITZ!Box login");
            return;
        }
        QJsonObject merged = *secret;
        merged.insert(FritzBoxApi::Phone::password, password);
        // The widgets read the password once they see the new details.
        AccountStore::instance()->writeSecret(accountId, merged, [this, accountId, details]() {
            AccountStore::instance()->setDetails(accountId, details);
            cancel();
            emit phoneSaved();
        });
    });
}

void FritzBoxAccountLogin::removePhone(const QString& accountId)
{
    QVariantMap details = AccountStore::instance()->account(accountId).value("details").toMap();
    for (const char* field : phoneFields)
        details.remove(field);
    AccountStore::instance()->setDetails(accountId, details);
}

void FritzBoxAccountLogin::start()
{
    m_tr064.abort();
    m_errorString.clear();
    m_state = State::Connecting;
    emit stateChanged();
}

void FritzBoxAccountLogin::cancel()
{
    m_tr064.abort();
    m_errorString.clear();
    m_state = State::Idle;
    emit stateChanged();
}

void FritzBoxAccountLogin::fail(const QString& errorString)
{
    m_tr064.abort();
    m_errorString = errorString;
    m_state = State::Failed;
    emit stateChanged();
}

#include "moc_fritzboxaccountlogin.cpp"
