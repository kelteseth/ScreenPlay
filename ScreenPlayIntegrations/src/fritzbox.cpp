// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "fritzbox.h"
#include "accountstore.h"
#include "fritzboxapi.h"

#include <QLoggingCategory>
#include <QUrlQuery>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsFritzBox, "screenplay.integrations.fritzbox")

FritzBox::FritzBox(QObject* parent)
    : QObject(parent)
{
    m_rateTimer.setInterval(5000);
    connect(&m_rateTimer, &QTimer::timeout, this, &FritzBox::pollRates);
    m_lineTimer.setInterval(30000);
    connect(&m_lineTimer, &QTimer::timeout, this, &FritzBox::pollLine);
    m_callListTimer.setInterval(5 * 60000);
    connect(&m_callListTimer, &QTimer::timeout, this, &FritzBox::loadCalls);
    // The box writes a finished call to its list a moment after hanging up.
    m_callListDelay.setSingleShot(true);
    m_callListDelay.setInterval(1500);
    connect(&m_callListDelay, &QTimer::timeout, this, &FritzBox::loadCalls);
    m_retryTimer.setSingleShot(true);
    m_retryTimer.setInterval(10000);
    connect(&m_retryTimer, &QTimer::timeout, this, &FritzBox::verify);
    m_callMonitorRetry.setSingleShot(true);
    m_callMonitorRetry.setInterval(30000);
    connect(&m_callMonitorRetry, &QTimer::timeout, this, &FritzBox::connectCallMonitor);

    connect(&m_callMonitor, &QTcpSocket::stateChanged, this, [this](QAbstractSocket::SocketState state) {
        if (state == QAbstractSocket::ConnectedState || state == QAbstractSocket::UnconnectedState)
            emit callMonitorConnectedChanged();
        if (state == QAbstractSocket::ConnectedState)
            m_callMonitorRetry.stop();
        if (state == QAbstractSocket::UnconnectedState) {
            setActiveCalls({ });
            if (m_watchCalls && m_connectionState == ConnectionState::Connected)
                m_callMonitorRetry.start();
        }
    });
    connect(&m_callMonitor, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
        qCDebug(integrationsFritzBox) << "Call monitor:" << error << m_callMonitor.errorString();
    });
    connect(&m_callMonitor, &QTcpSocket::readyRead, this, [this]() {
        while (m_callMonitor.canReadLine())
            onCallMonitorLine(QString::fromUtf8(m_callMonitor.readLine()));
    });
    connect(AccountStore::instance(), &AccountStore::accountsChanged, this, &FritzBox::useAccount);
    useAccount();
}

void FritzBox::setAccountId(const QString& accountId)
{
    if (m_accountId == accountId)
        return;
    m_accountId = accountId;
    emit accountIdChanged();
    useAccount();
}

void FritzBox::setWatchNetwork(bool watch)
{
    if (m_watchNetwork == watch)
        return;
    m_watchNetwork = watch;
    emit watchNetworkChanged();
    stopWatching();
    startWatching();
}

void FritzBox::setWatchCalls(bool watch)
{
    if (m_watchCalls == watch)
        return;
    m_watchCalls = watch;
    emit watchCallsChanged();
    stopWatching();
    startWatching();
}

// Picks up the account named in the widget's settings, or the only one there
// is, and follows it when accounts are added or removed in ScreenPlay. A
// refused login keeps its account id, so adding the box again with a new
// password has to be picked up as well.
void FritzBox::useAccount()
{
    const QString resolved = AccountStore::instance()->resolve(FritzBoxApi::service, m_accountId);
    const QVariantMap account = AccountStore::instance()->account(resolved);
    const QVariantMap details = account.value("details").toMap();
    const QString host = details.value("host").toString();
    const bool sameAccount = resolved == m_resolvedAccount && host == m_host;
    if (sameAccount && m_connectionState != ConnectionState::NoAccount && m_connectionState != ConnectionState::Disconnected)
        return;
    stopWatching();
    m_tr064.abort();
    m_retryTimer.stop();
    clearData();
    setErrorString({ });
    m_resolvedAccount = resolved;
    m_host = host;
    const QString name = account.value("name").toString();
    const QString model = details.value("model").toString();
    if (m_boxName != name || m_boxModel != model) {
        m_boxName = name;
        m_boxModel = model;
        emit boxChanged();
    }
    if (resolved.isEmpty()) {
        setConnectionState(ConnectionState::NoAccount);
        return;
    }
    setConnectionState(ConnectionState::Connecting);
    AccountStore::instance()->readSecret(resolved, this, [this, resolved](std::optional<QJsonObject> secret) {
        if (resolved != m_resolvedAccount)
            return;
        if (!secret) {
            setErrorString("Could not read the FRITZ!Box login");
            setConnectionState(ConnectionState::Disconnected);
            return;
        }
        m_tr064.setServer(FritzBoxApi::baseUrl(m_host), secret->value("username").toString(), secret->value("password").toString());
        verify();
    });
}

void FritzBox::verify()
{
    const auto& info = FritzBoxApi::deviceInfo;
    m_tr064.call(info.controlPath, info.type, "GetInfo", { }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result) {
            if (!handleError(result.error())) {
                setErrorString(result.error().message);
                setConnectionState(ConnectionState::Disconnected);
            }
            return;
        }
        setErrorString({ });
        setConnectionState(ConnectionState::Connected);
        startWatching();
    });
}

void FritzBox::startWatching()
{
    if (m_connectionState != ConnectionState::Connected)
        return;
    if (m_watchNetwork) {
        pollRates();
        pollLine();
        m_rateTimer.start();
        m_lineTimer.start();
    }
    if (m_watchCalls) {
        loadPhonebooks();
        loadCalls();
        m_callListTimer.start();
        connectCallMonitor();
    }
}

void FritzBox::stopWatching()
{
    m_rateTimer.stop();
    m_lineTimer.stop();
    m_callListTimer.stop();
    m_callListDelay.stop();
    m_ratesPending = false;
    // Aborting a connected socket schedules a retry, which is stopped next.
    m_callMonitor.abort();
    m_callMonitorRetry.stop();
}

// The box's online monitor: the data rates of the last 100 seconds, one
// sample every five seconds, and the line's maximum. GetAddonInfos would
// need the unauthenticated UPnP service, which users may have turned off,
// and GetCommonLinkProperties reports the maximum in bits or kilobits per
// second depending on the line.
void FritzBox::pollRates()
{
    if (m_ratesPending)
        return;
    m_ratesPending = true;
    const auto& wan = FritzBoxApi::wanCommon;
    m_tr064.call(wan.controlPath, wan.type, "X_AVM-DE_GetOnlineMonitor", { { "NewSyncGroupIndex", "0" } }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        m_ratesPending = false;
        if (!result) {
            if (!handleError(result.error()))
                qCWarning(integrationsFritzBox) << "Cannot read the online monitor:" << result.error().message;
            return;
        }
        const QVariantList down = FritzBoxApi::samples(result->value("Newds_current_bps"));
        const QVariantList up = FritzBoxApi::samples(result->value("Newus_current_bps"));
        updateNetwork({
            { "downstreamRate", down.isEmpty() ? QVariant(0) : down.last() },
            { "upstreamRate", up.isEmpty() ? QVariant(0) : up.last() },
            { "downstreamHistory", down },
            { "upstreamHistory", up },
            { "downstreamMax", result->value("Newmax_ds").toLongLong() },
            { "upstreamMax", result->value("Newmax_us").toLongLong() },
        });
    });
}

void FritzBox::pollLine()
{
    pollConnection(false);
    pollDevices();
}

// Depending on the line, the internet connection is a WANIPConnection or a
// WANPPPConnection. A box may not offer the other one at all, or report it
// as unconfigured.
void FritzBox::pollConnection(bool ppp)
{
    const FritzBoxApi::Service& connection = ppp ? FritzBoxApi::wanPpp : FritzBoxApi::wanIp;
    m_tr064.call(connection.controlPath, connection.type, "GetStatusInfo", { }, [this, ppp, connection](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result && handleError(result.error()))
            return;
        const bool online = result && result->value("NewConnectionStatus") == "Connected";
        if (!online && !ppp) {
            pollConnection(true);
            return;
        }
        if (!online) {
            updateNetwork({ { "online", false }, { "uptime", QVariant() }, { "externalIp", QVariant() } });
            return;
        }
        updateNetwork({ { "online", true }, { "uptime", result->value("NewUptime").toLongLong() } });
        m_tr064.call(connection.controlPath, connection.type, "GetExternalIPAddress", { }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
            if (!result) {
                handleError(result.error());
                return;
            }
            updateNetwork({ { "externalIp", result->value("NewExternalIPAddress") } });
        });
    });
}

void FritzBox::pollDevices()
{
    const auto& hosts = FritzBoxApi::hosts;
    m_tr064.call(hosts.controlPath, hosts.type, "X_AVM-DE_GetHostListPath", { }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result) {
            // FRITZ!OS before 7.10 has no host list file.
            if (!handleError(result.error()))
                qCDebug(integrationsFritzBox) << "No host list:" << result.error().message;
            return;
        }
        m_tr064.get(QUrl(result->value("NewX_AVM-DE_HostListPath")), [this](std::expected<QByteArray, Tr064Client::Error> list) {
            if (!list) {
                handleError(list.error());
                return;
            }
            updateNetwork(FritzBoxApi::deviceCounts(*list));
        });
    });
}

void FritzBox::loadCalls()
{
    const auto& onTel = FritzBoxApi::onTel;
    m_tr064.call(onTel.controlPath, onTel.type, "GetCallList", { }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result) {
            if (handleError(result.error()))
                return;
            qCWarning(integrationsFritzBox) << "Cannot read the call list:" << result.error().code << result.error().message;
            m_callsErrorString = "The FRITZ!Box user may not read the call list. Allow it \"Voice messages, faxes and call list\" in the FRITZ!Box under System ▸ FRITZ!Box Users.";
            emit callsChanged();
            return;
        }
        QUrl url(result->value("NewCallListURL"));
        QUrlQuery query(url);
        query.addQueryItem("max", QString::number(FritzBoxApi::maxCalls));
        url.setQuery(query);
        m_tr064.get(url, [this](std::expected<QByteArray, Tr064Client::Error> list) {
            if (!list) {
                handleError(list.error());
                return;
            }
            const QVariantList calls = withContactNames(FritzBoxApi::callList(*list));
            if (calls == m_calls && m_callsErrorString.isEmpty())
                return;
            m_calls = calls;
            m_callsErrorString.clear();
            emit callsChanged();
        });
    });
}

// The call monitor sends only numbers; the names come from the box's phone
// books.
void FritzBox::loadPhonebooks()
{
    const auto& onTel = FritzBoxApi::onTel;
    m_tr064.call(onTel.controlPath, onTel.type, "GetPhonebookList", { }, [this, onTel](std::expected<Tr064Client::Arguments, Tr064Client::Error> result) {
        if (!result) {
            if (!handleError(result.error()))
                qCDebug(integrationsFritzBox) << "No phone books:" << result.error().message;
            return;
        }
        const QStringList ids = result->value("NewPhonebookList").split(',', Qt::SkipEmptyParts);
        for (const QString& id : ids) {
            m_tr064.call(onTel.controlPath, onTel.type, "GetPhonebook", { { "NewPhonebookID", id.trimmed() } }, [this](std::expected<Tr064Client::Arguments, Tr064Client::Error> book) {
                if (!book) {
                    handleError(book.error());
                    return;
                }
                m_tr064.get(QUrl(book->value("NewPhonebookURL")), [this](std::expected<QByteArray, Tr064Client::Error> xml) {
                    if (!xml) {
                        handleError(xml.error());
                        return;
                    }
                    m_contacts.insert(FritzBoxApi::phonebook(*xml));
                    m_contactList.append(FritzBoxApi::phonebookEntries(*xml));
                    std::ranges::sort(m_contactList, [](const QVariant& a, const QVariant& b) {
                        return QString::localeAwareCompare(a.toMap().value("name").toString(), b.toMap().value("name").toString()) < 0;
                    });
                    emit contactsChanged();
                    // The call list may have come first.
                    const QVariantList calls = withContactNames(m_calls);
                    if (calls != m_calls) {
                        m_calls = calls;
                        emit callsChanged();
                    }
                    setActiveCalls(withContactNames(m_activeCalls));
                });
            });
        }
    });
}

void FritzBox::connectCallMonitor()
{
    if (!m_watchCalls || m_connectionState != ConnectionState::Connected)
        return;
    m_callMonitor.abort();
    m_callMonitorRetry.stop();
    m_callMonitor.connectToHost(m_tr064.baseUrl().host(), FritzBoxApi::callMonitorPort);
}

void FritzBox::onCallMonitorLine(const QString& line)
{
    const std::optional<FritzBoxApi::CallEvent> event = FritzBoxApi::callEvent(line);
    if (!event) {
        qCDebug(integrationsFritzBox) << "Unknown call monitor line:" << line;
        return;
    }
    using Kind = FritzBoxApi::CallEvent::Kind;
    QVariantList calls = m_activeCalls;
    const auto it = std::ranges::find_if(calls, [&event](const QVariant& call) { return call.toMap().value("id") == event->connectionId; });
    const QString name = m_contacts.value(FritzBoxApi::numberKey(event->number));
    switch (event->kind) {
    case Kind::Ring:
    case Kind::Call: {
        const QVariantMap call {
            { "id", event->connectionId },
            { "direction", event->kind == Kind::Ring ? "incoming" : "outgoing" },
            { "state", event->kind == Kind::Ring ? "ringing" : "dialing" },
            { "number", event->number },
            { "name", name },
            { "since", QDateTime::currentDateTime() },
        };
        if (it == calls.end())
            calls.append(call);
        else
            *it = call;
        break;
    }
    case Kind::Connect: {
        if (it == calls.end())
            return;
        QVariantMap call = it->toMap();
        call.insert("state", "connected");
        call.insert("since", QDateTime::currentDateTime());
        if (call.value("number").toString().isEmpty() && !event->number.isEmpty()) {
            call.insert("number", event->number);
            call.insert("name", name);
        }
        *it = call;
        break;
    }
    case Kind::Disconnect:
        if (it != calls.end())
            calls.erase(it);
        m_callListDelay.start();
        break;
    }
    setActiveCalls(calls);
}

/*!
    \brief The phone book name for \a number in any of its spellings, or an
           empty string.
*/
QString FritzBox::contactName(const QString& number) const
{
    const QString key = FritzBoxApi::numberKey(number);
    return key.isEmpty() ? QString() : m_contacts.value(key);
}

// Fills in the names the box left out from its phone books.
QVariantList FritzBox::withContactNames(QVariantList calls) const
{
    for (QVariant& call : calls) {
        QVariantMap entry = call.toMap();
        if (!entry.value("name").toString().isEmpty())
            continue;
        const QString name = m_contacts.value(FritzBoxApi::numberKey(entry.value("number").toString()));
        if (name.isEmpty())
            continue;
        entry.insert("name", name);
        call = entry;
    }
    return calls;
}

// Handles the errors that concern the whole box rather than one request.
bool FritzBox::handleError(const Tr064Client::Error& error)
{
    using Kind = Tr064Client::Error::Kind;
    if (error.kind == Kind::Unauthorized) {
        stopWatching();
        m_tr064.abort();
        setErrorString("The FRITZ!Box did not accept the login. Add it again in ScreenPlay ▸ Settings ▸ Accounts.");
        setConnectionState(ConnectionState::Disconnected);
        return true;
    }
    if (error.kind == Kind::Unreachable) {
        stopWatching();
        m_tr064.abort();
        // Readings of a box that is gone would be stale; past calls are not.
        if (!m_network.isEmpty()) {
            m_network.clear();
            emit networkChanged();
        }
        setErrorString(QString("Cannot reach the FRITZ!Box at %1").arg(m_host));
        setConnectionState(ConnectionState::Connecting);
        m_retryTimer.start();
        return true;
    }
    return false;
}

// An invalid value removes its key.
void FritzBox::updateNetwork(const QVariantMap& values)
{
    QVariantMap network = m_network;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (it.value().isValid())
            network.insert(it.key(), it.value());
        else
            network.remove(it.key());
    }
    if (network == m_network)
        return;
    m_network = network;
    emit networkChanged();
}

void FritzBox::setActiveCalls(const QVariantList& calls)
{
    if (m_activeCalls == calls)
        return;
    m_activeCalls = calls;
    emit activeCallsChanged();
}

void FritzBox::setConnectionState(ConnectionState state)
{
    if (m_connectionState == state)
        return;
    m_connectionState = state;
    emit connectionStateChanged();
}

void FritzBox::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

void FritzBox::clearData()
{
    m_contacts.clear();
    if (!m_contactList.isEmpty()) {
        m_contactList.clear();
        emit contactsChanged();
    }
    setActiveCalls({ });
    if (!m_network.isEmpty()) {
        m_network.clear();
        emit networkChanged();
    }
    if (!m_calls.isEmpty() || !m_callsErrorString.isEmpty()) {
        m_calls.clear();
        m_callsErrorString.clear();
        emit callsChanged();
    }
}

#include "moc_fritzbox.cpp"
