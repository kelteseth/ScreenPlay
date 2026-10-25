// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "fritzboxaccountlogin.h"
#include "accountstore.h"
#include "fritzboxapi.h"

#include <QLoggingCategory>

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
    m_errorString.clear();
    m_state = State::Connecting;
    emit stateChanged();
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
        const QString id = AccountStore::instance()->add(
            FritzBoxApi::service,
            serial.isEmpty() ? url.toString() : serial,
            name,
            { { "host", address }, { "model", model } },
            { { "username", username.trimmed() }, { "password", password } });
        cancel();
        emit accountAdded(id);
    });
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
