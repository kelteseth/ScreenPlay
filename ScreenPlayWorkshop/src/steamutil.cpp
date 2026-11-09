// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "steamutil.h"

#include <QLoggingCategory>
#include <QStandardPaths>

#include "steam/steam_api.h"
#include "steamasynccall.h"

Q_LOGGING_CATEGORY(steamUtil, "screenplay.workshop.steamutil")

namespace ScreenPlayWorkshop {

namespace {
    int s_steamUsers = 0;
}

SteamUtil::SteamUtil(QObject* parent)
    : QObject(parent)
    , m_enabled(!QStandardPaths::isTestModeEnabled())
    , m_calls(std::make_unique<QObject>())
{
    connect(&m_pollTimer, &QTimer::timeout, this, []() { SteamAPI_RunCallbacks(); });
    m_pollTimer.setInterval(100);
}

SteamUtil::~SteamUtil()
{
    m_pollTimer.stop();
    m_calls.reset();
    for (; m_runningCalls > 0; --m_runningCalls)
        releaseSteam();
}

/*!
    \brief Loads Steam if nothing else has it loaded yet. Every successful call
           needs one releaseSteam(). Returns \c false if Steam could not load,
           for example because the client is not running.
*/
bool SteamUtil::acquireSteam()
{
    if (s_steamUsers == 0 && !SteamAPI_Init()) {
        qCWarning(steamUtil) << "SteamAPI_Init failed";
        return false;
    }
    ++s_steamUsers;
    return true;
}

/*!
    \brief Gives up one acquireSteam(). The last one unloads Steam.
*/
void SteamUtil::releaseSteam()
{
    if (s_steamUsers == 0) {
        qCWarning(steamUtil) << "releaseSteam without acquireSteam";
        return;
    }
    if (--s_steamUsers == 0)
        SteamAPI_Shutdown();
}

void SteamUtil::setEnabled(const bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;
    emit enabledChanged(m_enabled);
}

/*!
    \brief Unsubscribes the user from the Workshop item \a publishedFileID.
           Steam stays loaded until \c unsubscribeFinished reports the result.
    \return \c false if nothing was sent to Steam: disabled, an invalid id, or
            Steam could not load.
*/
bool SteamUtil::unsubscribe(const QVariant& publishedFileID)
{
    if (!m_enabled) {
        qCInfo(steamUtil) << "Disabled, not unsubscribing from" << publishedFileID;
        return false;
    }

    const PublishedFileId_t fileID = publishedFileID.toULongLong();
    if (fileID == 0) {
        qCWarning(steamUtil) << "Invalid published file id:" << publishedFileID;
        return false;
    }

    if (!acquireSteam())
        return false;

    const SteamAPICall_t apiCall = SteamUGC() ? SteamUGC()->UnsubscribeItem(fileID) : k_uAPICallInvalid;
    const auto* call = SteamAsyncCall<RemoteStorageUnsubscribePublishedFileResult_t>::create(apiCall, [this, publishedFileID](auto* result, bool ioFailure) {
        const bool success = !ioFailure && result->m_eResult == k_EResultOK;
        if (!success)
            qCWarning(steamUtil) << "Could not unsubscribe from" << publishedFileID << "ioFailure:" << ioFailure;
        emit unsubscribeFinished(publishedFileID, success);
        // This runs inside SteamAPI_RunCallbacks, which must return before
        // Steam may unload.
        QTimer::singleShot(0, this, &SteamUtil::finishCall); }, m_calls.get());
    if (!call) {
        releaseSteam();
        return false;
    }

    ++m_runningCalls;
    m_pollTimer.start();
    return true;
}

void SteamUtil::finishCall()
{
    --m_runningCalls;
    if (m_runningCalls == 0)
        m_pollTimer.stop();
    releaseSteam();
}

} // namespace ScreenPlayWorkshop

#include "moc_steamutil.cpp"
