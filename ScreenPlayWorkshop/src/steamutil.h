// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <QObject>
#include <QTimer>
#include <QVariant>
#include <memory>

namespace ScreenPlayWorkshop {

/*!
    \class ScreenPlayWorkshop::SteamUtil
    \inmodule ScreenPlayWorkshop
    \brief Steam tasks for code outside the Workshop tab. Loads Steam only while
           a task runs, and does nothing while disabled.

    Disabled by default under QStandardPaths test mode (\c --isolated-appdata),
    so a test run can never change the subscriptions of the real Steam account.
*/
class SteamUtil : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged FINAL)

public:
    explicit SteamUtil(QObject* parent = nullptr);
    ~SteamUtil() override;

    // SteamAPI_Init is not reference counted: the first SteamAPI_Shutdown ends
    // Steam for the whole process. Everything that loads Steam alongside
    // SteamWorkshop must use these instead.
    static bool acquireSteam();
    static void releaseSteam();

    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    bool unsubscribe(const QVariant& publishedFileID);

signals:
    void enabledChanged(bool enabled);
    void unsubscribeFinished(const QVariant& publishedFileID, bool success);

private:
    void finishCall();

    bool m_enabled = true;
    int m_runningCalls = 0;
    QTimer m_pollTimer;
    // Holds the pending Steam calls, so they can be cancelled before Steam unloads.
    std::unique_ptr<QObject> m_calls;
};

} // namespace ScreenPlayWorkshop
