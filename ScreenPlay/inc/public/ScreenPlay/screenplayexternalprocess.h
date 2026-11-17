// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <memory>
#include <optional>

#include "ScreenPlay/globalvariables.h"
#include "ScreenPlay/installedcontentdata.h"
#include "ScreenPlay/projectsettingslistmodel.h"
#include "ScreenPlay/sdkconnection.h"
#include "ScreenPlayCore/globalenums.h"
#include "ScreenPlayCore/processmanager.h"
#include "ScreenPlayCore/util.h"

namespace ScreenPlay {

class ScreenPlayExternalProcess : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    // Q_PROPERTY declarations for common app properties
    Q_PROPERTY(QString appID READ appID WRITE setAppID NOTIFY appIDChanged FINAL)
    Q_PROPERTY(qint64 processID READ processID WRITE setProcessID NOTIFY processIDChanged FINAL)
    Q_PROPERTY(bool isConnected READ isConnected WRITE setIsConnected NOTIFY isConnectedChanged FINAL)
    Q_PROPERTY(QString absolutePath READ absolutePath NOTIFY absolutePathChanged FINAL)
    Q_PROPERTY(QString previewImage READ previewImage NOTIFY previewImageChanged FINAL)
    Q_PROPERTY(ContentTypes::InstalledType type READ type NOTIFY typeChanged FINAL)
    Q_PROPERTY(ScreenPlay::ScreenPlayEnums::AppState state READ state WRITE setState NOTIFY stateChanged FINAL)

public:
    explicit ScreenPlayExternalProcess(
        const QString& appID,
        const std::shared_ptr<GlobalVariables>& globalVariables,
        const InstalledContentData& contentData,
        QObject* parent = nullptr);

    virtual ~ScreenPlayExternalProcess();

    virtual bool start() = 0;
    virtual QCoro::Task<Result> close() = 0;

    void setSDKConnection(std::unique_ptr<SDKConnection> connection);
    std::shared_ptr<ProjectSettingsListModel> getProjectSettingsListModel() { return m_projectSettingsListModel; }

    /*!
        \brief Force-kills the process via the OS and stops all
               monitoring timers. Last-resort cleanup when the cooperative
               quit-command path failed or the process never connected.
               Returns true when the process is gone afterwards.
    */
    bool terminate();

    // Live OS state of the process. InvalidPID until start() has assigned
    // m_processID.
    ProcessManager::ProcessState processState() const { return m_processManager.getProcessState(m_processID); }

    // Exit code of the last run. Empty while it runs, and for a process that
    // was not started through startProcess().
    std::optional<int> exitCode() const { return m_exitCode; }

    /*!
        \brief Why the last run ended, as a sentence for the user. Empty when
               it is still running or closed without an error.
    */
    virtual QString exitReason() const;

    // Sends a JSON frame to the process. Returns false when it is not
    // connected (yet).
    bool sendJsonMessage(const QJsonObject& obj);

    // Common getters
    QString appID() const { return m_appID; }
    qint64 processID() const { return m_processID; }
    bool isConnected() const { return m_isConnected; }
    QString absolutePath() const { return m_contentData.absolutePath(); }
    QString previewImage() const { return m_contentData.previewImage(); }
    ContentTypes::InstalledType type() const { return m_contentData.type(); }
    ScreenPlay::ScreenPlayEnums::AppState state() const { return m_state; }
    // Port of the process's chuck server, 0 unless the manager runs under chuck.
    quint16 testerPort() const { return m_testerPort; }

    // Access to content data for error reporting
    const InstalledContentData& contentData() const { return m_contentData; }

signals:
    void appIDChanged(QString appID);
    void processIDChanged(qint64 processID);
    void isConnectedChanged(bool isConnected);
    void absolutePathChanged(QString absolutePath);
    void previewImageChanged(QString previewImage);
    void typeChanged(ContentTypes::InstalledType type);
    void stateChanged(ScreenPlay::ScreenPlayEnums::AppState state);
    void requestClose(const QString& appID);
    void error(const QString& msg);

    /*!
        \brief Emitted when the external process fails to restart after multiple attempts.

        \param appID The application ID of the failed process
        \param message A descriptive error message for the user

        This signal is emitted when the process has crashed or timed out and all
        restart attempts have failed. The message should be displayed to the user
        to inform them of the issue.
    */
    void restartFailed(const QString& appID, const QString& message);

    /*!
        \brief Emitted once when the process is no longer running.

        A process started through startProcess() reports this itself. One that
        had to be started detached (the Godot wallpaper on macOS, launched
        through \c open) is polled by PID instead, while somebody waits for it
        to start or to close.
    */
    void processExited();

public slots:
    void processExit(int exitCode, QProcess::ExitStatus exitStatus);
    void setAppID(QString appID);
    void setProcessID(qint64 processID);
    void setIsConnected(bool isConnected);
    void setState(ScreenPlay::ScreenPlayEnums::AppState state);

protected:
    virtual void setupSDKConnection();
    virtual void handleProcessError(QProcess::ProcessError error);

    /*!
        \brief Called on every m_pingAliveTimer timeout that fired on time.
               Connected exactly once in the constructor - subclasses must
               override instead of connecting their own handler, otherwise
               setupSDKConnection() (which runs again on every crash-restart)
               accumulates duplicate handlers.

        Base implementation: PID poll (wallpapers do not restart the timer,
        their ping frames are dropped). ScreenPlayWidget restarts the timer
        on each received ping, so its override sees the timeout as "no ping
        arrived" and tells a dead process from a hung one.
    */
    virtual void onPingAliveTimeout();

    // Every start of m_pingAliveTimer goes through here, so a late timeout
    // can be told from one that fired on time.
    void startPingAliveTimer();

    /*!
        \brief Starts/stops the PID poll behind processExited(). Only needed
               for a process that was started detached; one started through
               startProcess() reports its exit itself and is not polled.
    */
    void startProcessWatchdog();
    void stopProcessWatchdog();

    /*!
        \brief Handles timeout or crash events by attempting to restart the process.

        This method is called when the external process times out or crashes. It will
        attempt to restart the process up to MAX_RESTART_ATTEMPTS times. If all attempts
        fail, it emits the restartFailed signal.
    */
    virtual void handleTimeoutOrCrash();

    /*!
        \brief Attempts to restart the external process.

        \return true if the restart was successful, false otherwise.

        This method kills the existing process and attempts to start a new one.
        If successful, it resets the retry count and updates the state.
    */
    virtual bool attemptRestart();

    /*!
        \brief Starts \a program as a child of this app and records its PID.
               Not detached: only a child reports its exit code, and a
               wallpaper or widget quits anyway once the app is gone.
    */
    bool startProcess(const QString& program, const QStringList& arguments);

    // "--tester-port <free port>" while the manager runs under chuck, else empty.
    QStringList testerArguments();

    const std::shared_ptr<GlobalVariables> m_globalVariables;
    std::unique_ptr<SDKConnection> m_connection;
    std::shared_ptr<ProjectSettingsListModel> m_projectSettingsListModel;

    ProcessManager m_processManager;
    std::unique_ptr<QProcess> m_process = std::make_unique<QProcess>();
    quint16 m_testerPort { 0 };
    QTimer m_pingAliveTimer;
    QElapsedTimer m_pingAliveElapsed;
    QElapsedTimer m_startElapsed;
    QTimer m_restartDelayTimer;
    QTimer m_stabilityTimer;
    QTimer m_processWatchdog;
    QStringList m_appArgumentsList;

    QString m_appID;
    InstalledContentData m_contentData;
    ScreenPlay::ScreenPlayEnums::AppState m_state = ScreenPlay::ScreenPlayEnums::AppState::NotSet;

    bool m_isConnected { false };
    qint64 m_processID { 0 };
    std::optional<int> m_exitCode;
    QProcess::ExitStatus m_exitStatus { QProcess::NormalExit };
    int m_retryCount { 0 };
    bool m_isRestartingInProgress { false };

    // Maximum number of restart attempts before giving up
    static constexpr int MAX_RESTART_ATTEMPTS = 2;
    // Delay between restart attempts in milliseconds
    static constexpr int RESTART_DELAY_MS = 2000;
    // Time to wait before considering the process stable and resetting retry count
    static constexpr int STABILITY_PERIOD_MS = 30000; // 30 seconds
    // How often the PID is polled while somebody waits for the process to
    // start up or exit. Only the detection granularity - not a timeout.
    static constexpr int PROCESS_WATCHDOG_INTERVAL_MS = 250;
    // How long a cooperative quit may take before the process is force-killed.
    static constexpr std::chrono::milliseconds QUIT_GRACE_PERIOD_MS { 7500 };
    // A ping timeout that fires later than this was held up, see
    // pingAliveTimerFired().
    static constexpr int PING_ALIVE_MAX_DELAY_MS = 500;

private:
    void handleProcessGone();
    void pingAliveTimerFired();
    void logStandardError();
    QString logName() const;
};
}
