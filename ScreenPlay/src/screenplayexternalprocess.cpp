// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/screenplayexternalprocess.h"
#include "ScreenPlayCore/logginghandler.h"
#include "ScreenPlayCore/util.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QProcessEnvironment>
#include <QTcpServer>

using namespace Qt::StringLiterals;

Q_LOGGING_CATEGORY(screenPlayExternalProcess, "screenplay.screenplayexternalprocess")

namespace ScreenPlay {

ScreenPlayExternalProcess::ScreenPlayExternalProcess(
    const QString& appID,
    const std::shared_ptr<GlobalVariables>& globalVariables,
    const InstalledContentData& contentData,
    QObject* parent)
    : QObject(parent)
    , m_globalVariables(globalVariables)
    , m_appID(appID)
    , m_contentData(contentData)
{
    QObject::connect(m_process.get(), QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, &ScreenPlayExternalProcess::processExit);
    QObject::connect(m_process.get(), &QProcess::errorOccurred,
        this, &ScreenPlayExternalProcess::handleProcessError);
    QObject::connect(m_process.get(), &QProcess::readyReadStandardError,
        this, &ScreenPlayExternalProcess::logStandardError);

    // Setup restart delay timer
    m_restartDelayTimer.setSingleShot(true);
    QObject::connect(&m_restartDelayTimer, &QTimer::timeout, this, [this]() {
        if (!attemptRestart()) {
            // If restart attempt failed, emit failure signal with user-friendly message
            QString contentTitle = m_contentData.title().isEmpty()
                ? tr("Untitled Content")
                : m_contentData.title();
            QString contentTypeStr = ContentTypes::toString(m_contentData.type());

            // Include path info for better identification if title is generic
            QString locationInfo;
            if (!m_contentData.absolutePath().isEmpty()) {
                QFileInfo pathInfo(m_contentData.absolutePath());
                locationInfo = tr(" from '%1'").arg(pathInfo.fileName());
            }

            QString errorMsg = tr("'%1' (%2)%3 could not be restarted (attempt %4 of %5).")
                                   .arg(contentTitle)
                                   .arg(contentTypeStr)
                                   .arg(locationInfo)
                                   .arg(m_retryCount)
                                   .arg(MAX_RESTART_ATTEMPTS);

            qCCritical(screenPlayExternalProcess) << "Restart attempt failed for" << m_appID << ":" << errorMsg;
            emit restartFailed(m_appID, errorMsg);
        }
    });

    // Setup stability timer - only reset retry count after process is stable
    m_stabilityTimer.setSingleShot(true);
    QObject::connect(&m_stabilityTimer, &QTimer::timeout, this, [this]() {
        if (m_isConnected && m_retryCount > 0) {
            qCInfo(screenPlayExternalProcess) << "Process" << m_appID << "has been stable for" << STABILITY_PERIOD_MS << "ms, resetting retry count";
            m_retryCount = 0;
        }
    });

    // Connect the ping-alive handler exactly once. setupSDKConnection() runs
    // again on every crash-restart reconnect - connecting there accumulated
    // one duplicate handler per restart. Virtual so ScreenPlayWidget can
    // supply its no-ping semantics without a second connection.
    m_pingAliveTimer.setInterval(GlobalVariables::contentPingAliveIntervalMS);
    QObject::connect(&m_pingAliveTimer, &QTimer::timeout, this, &ScreenPlayExternalProcess::pingAliveTimerFired);

    // A detached process never delivers QProcess::finished, so its death is
    // polled - but only while start()/close() are waiting for it, and in one
    // place instead of once per caller.
    m_processWatchdog.setInterval(PROCESS_WATCHDOG_INTERVAL_MS);
    QObject::connect(&m_processWatchdog, &QTimer::timeout, this, [this]() {
        if (processState() == ProcessManager::ProcessState::Running)
            return;

        m_processWatchdog.stop();
        qCInfo(screenPlayExternalProcess) << "Process" << m_processID << "of" << m_appID << "has exited";
        handleProcessGone();
    });
}

/*!
    \brief A process that was told to quit may still be fading out when its
           owner is dropped. Destroying its QProcess would kill it mid-fade, so
           it is handed to the application, which lets it finish and only
           kills it if it overstays the grace period.
*/
ScreenPlayExternalProcess::~ScreenPlayExternalProcess()
{
    if (m_process->state() == QProcess::NotRunning)
        return;
    if (m_state != ScreenPlayEnums::AppState::Closing && m_state != ScreenPlayEnums::AppState::ClosedGracefully)
        return;

    QProcess* process = m_process.release();
    process->disconnect(this);
    process->setParent(QCoreApplication::instance());
    QObject::connect(process, &QProcess::finished, process, &QObject::deleteLater);
    QTimer::singleShot(QUIT_GRACE_PERIOD_MS, process, [process]() { process->kill(); });
}

bool ScreenPlayExternalProcess::startProcess(const QString& program, const QStringList& arguments)
{
    if (m_process->state() != QProcess::NotRunning) {
        // The exit of the instance being replaced must not be taken for the
        // exit of the new one.
        const QSignalBlocker blocker(m_process.get());
        m_process->kill();
        if (!m_process->waitForFinished(3000)) {
            qCCritical(screenPlayExternalProcess) << "Process" << m_processID << "of" << m_appID << "could not be stopped, not starting a second one";
            return false;
        }
    }

    m_exitCode.reset();
    m_exitStatus = QProcess::NormalExit;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // The override from the settings has to reach the wallpaper or widget too.
    if (ScreenPlayCore::LoggingHandler::verbose())
        environment.insert("QT_LOGGING_RULES", ScreenPlayCore::LoggingHandler::filterRules().replace('\n', ';'));
    m_process->setProcessEnvironment(environment);
    m_process->setProgram(program);
    m_process->setArguments(arguments);
    // Nobody reads stdout: it only repeats what the process writes to its own
    // log file, and left as a pipe QProcess would keep all of it in memory.
    // stderr stays a pipe and is drained by logStandardError().
    m_process->setStandardInputFile(QProcess::nullDevice());
    m_process->setStandardOutputFile(QProcess::nullDevice());
    m_process->start();
    if (!m_process->waitForStarted(5000)) {
        qCCritical(screenPlayExternalProcess) << "Could not start" << program << "for" << m_appID << ":" << m_process->errorString();
        return false;
    }
    setProcessID(m_process->processId());
    m_startElapsed.start();
    qCInfo(screenPlayExternalProcess).noquote() << "[" + logName() + "]" << "Started, pid" << m_processID;
    qCDebug(screenPlayExternalProcess) << program << arguments;
    return true;
}

/*!
    \brief Writes what the process printed to stderr into the log of this app.
           That is what a wallpaper or widget logs while it is not connected,
           and everything that does not pass through Qt: a failed assert,
           ffmpeg, the Godot wallpaper. A last line without a line break is
           only logged once the process has exited.
*/
void ScreenPlayExternalProcess::logStandardError()
{
    m_process->setReadChannel(QProcess::StandardError);
    const bool exited = m_process->state() == QProcess::NotRunning;
    while (m_process->canReadLine() || (exited && m_process->bytesAvailable() > 0)) {
        QString line = QString::fromLocal8Bit(m_process->readLine().trimmed());
        if (line.isEmpty())
            continue;
        // A wallpaper or widget that is not connected logs to stderr and
        // starts every message with its level.
        QtMsgType type = QtInfoMsg;
        const std::pair<QLatin1StringView, QtMsgType> levels[] = {
            { "Debug "_L1, QtDebugMsg }, { "Info "_L1, QtInfoMsg }, { "Warning "_L1, QtWarningMsg },
            { "Critical "_L1, QtCriticalMsg }, { "Fatal "_L1, QtCriticalMsg }
        };
        for (const auto& [prefix, level] : levels) {
            if (line.startsWith(prefix)) {
                type = level;
                line.remove(0, prefix.size());
                break;
            }
        }
        const QString message = "[" + logName() + "] " + line;
        const QMessageLogger logger(nullptr, 0, nullptr, screenPlayExternalProcess().categoryName());
        if (type == QtDebugMsg)
            logger.debug().noquote() << message;
        else if (type == QtWarningMsg)
            logger.warning().noquote() << message;
        else if (type == QtCriticalMsg)
            logger.critical().noquote() << message;
        else
            logger.info().noquote() << message;
    }
}

/*!
    \brief What log lines of this process are tagged with: the title of the
           content, or its folder if it has none, and the appID.
*/
QString ScreenPlayExternalProcess::logName() const
{
    const QString name = m_contentData.title().isEmpty()
        ? QFileInfo(m_contentData.absolutePath()).fileName()
        : m_contentData.title();
    return name.isEmpty() ? m_appID : name + " " + m_appID;
}

/*!
    \brief Translates "the process is gone" into the state machine, so callers
           can await a single state change instead of correlating two signals.
*/
void ScreenPlayExternalProcess::handleProcessGone()
{
    emit processExited();

    const bool neverConnected = m_state == ScreenPlayEnums::AppState::Starting
        || (m_state == ScreenPlayEnums::AppState::NotSet && !m_isConnected);

    if (m_state == ScreenPlayEnums::AppState::Closing) {
        // The quit command was honoured.
        setState(ScreenPlayEnums::AppState::ClosedGracefully);
    } else if (neverConnected) {
        // Died before it ever connected - broken content, not a crash to
        // restart.
        setState(ScreenPlayEnums::AppState::StartingFailed);
    } else {
        handleTimeoutOrCrash();
    }
}

QString ScreenPlayExternalProcess::exitReason() const
{
    if (!m_exitCode.has_value())
        return { };
    if (m_exitStatus == QProcess::CrashExit)
        return tr("It crashed (code %1).").arg(m_exitCode.value());
    if (m_exitCode.value() == 0)
        return { };
    return tr("It closed with error code %1.").arg(m_exitCode.value());
}

void ScreenPlayExternalProcess::startProcessWatchdog()
{
    // A process started through startProcess() reports its own exit.
    if (m_process->state() != QProcess::NotRunning)
        return;
    if (m_processID > 0)
        m_processWatchdog.start();
}

void ScreenPlayExternalProcess::stopProcessWatchdog()
{
    m_processWatchdog.stop();
}

void ScreenPlayExternalProcess::startPingAliveTimer()
{
    m_pingAliveElapsed.start();
    m_pingAliveTimer.start();
}

/*!
    \brief A timeout only says "no ping arrived" if this app was listening the
           whole interval. When the PC wakes from sleep, or the event loop was
           blocked, the timer fires late and before the pings that are waiting
           could be read. Such a timeout proves nothing and is dropped; the
           timer keeps running and the next one counts again.
*/
void ScreenPlayExternalProcess::pingAliveTimerFired()
{
    const qint64 elapsed = m_pingAliveElapsed.restart();
    if (elapsed > m_pingAliveTimer.interval() + PING_ALIVE_MAX_DELAY_MS)
        return;
    onPingAliveTimeout();
}

void ScreenPlayExternalProcess::onPingAliveTimeout()
{
    const std::optional<bool> running = m_processManager.isRunning(m_processID);
    // nullopt means the PID itself is invalid; a contained `false` means
    // the process exited. Both are a dead wallpaper/widget.
    if (!running.value_or(false)) {
        qCInfo(screenPlayExternalProcess) << "Process" << m_processID << "is gone (pid valid:" << running.has_value() << ")";
        handleTimeoutOrCrash();
    }
}

bool ScreenPlayExternalProcess::sendJsonMessage(const QJsonObject& obj)
{
    if (!m_connection)
        return false;
    return m_connection->sendMessage(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

bool ScreenPlayExternalProcess::terminate()
{
    m_pingAliveTimer.stop();
    m_restartDelayTimer.stop();
    m_stabilityTimer.stop();
    m_processWatchdog.stop();

    if (m_processID <= 0)
        return true;

    if (m_processManager.getProcessState(m_processID) != ProcessManager::ProcessState::Running)
        return true;

    qCInfo(screenPlayExternalProcess) << "Force-terminating process" << m_processID << "for" << m_appID;
    if (!m_processManager.terminateProcess(m_processID)) {
        qCWarning(screenPlayExternalProcess) << "Failed to terminate process" << m_processID;
        return false;
    }
    return true;
}

void ScreenPlayExternalProcess::setSDKConnection(std::unique_ptr<SDKConnection> connection)
{
    m_connection = std::move(connection);
    m_connection->setLogName(logName());
    setIsConnected(true);

    // Connected: liveness is the ping timer's job from here on.
    stopProcessWatchdog();

    // One line per process and tagged with its name: several processes
    // connect at the same time, so numbered steps interleave.
    QString connected = "[" + logName() + "] Connected";
    if (m_startElapsed.isValid())
        connected += " after " + QString::number(m_startElapsed.elapsed()) + " ms";
    if (m_retryCount > 0)
        connected += ", restart attempt " + QString::number(m_retryCount);
    qCInfo(screenPlayExternalProcess).noquote() << connected;

    // Don't reset retry count immediately - start stability timer instead
    if (m_retryCount > 0)
        m_stabilityTimer.start(STABILITY_PERIOD_MS);
    m_isRestartingInProgress = false;

    setupSDKConnection();
}

void ScreenPlayExternalProcess::setupSDKConnection()
{
    if (!m_connection) {
        return;
    }

    QObject::connect(m_connection.get(), &SDKConnection::disconnected, this, [this]() {
        setIsConnected(false);
        m_pingAliveTimer.stop();
        qCInfo(screenPlayExternalProcess) << "App:" << m_connection->appID() << "disconnected";

        // Only treat as timeout/crash if we're not in a closing state
        if (m_state != ScreenPlay::ScreenPlayEnums::AppState::Closing && m_state != ScreenPlay::ScreenPlayEnums::AppState::ClosingFailed && m_state != ScreenPlay::ScreenPlayEnums::AppState::ClosedGracefully) {
            setState(ScreenPlayEnums::AppState::Timeout);
            handleTimeoutOrCrash();
        } else {
            qCDebug(screenPlayExternalProcess) << "Connection closed during intentional shutdown for" << m_connection->appID();
        }
    });

    // Start ping alive monitoring after a grace period. The handler itself is
    // connected once in the constructor.
    QTimer::singleShot(1000, this, [this]() {
        if (m_connection)
            startPingAliveTimer();
    });
}

void ScreenPlayExternalProcess::handleProcessError(QProcess::ProcessError error)
{
    qCWarning(screenPlayExternalProcess) << "QProcess error occurred for app" << m_appID << ":" << error;

    switch (error) {
    case QProcess::FailedToStart:
        qCCritical(screenPlayExternalProcess) << "Process failed to start for app" << m_appID;
        setState(ScreenPlay::ScreenPlayEnums::AppState::StartingFailed);
        break;
    case QProcess::Crashed:
        // QProcess::finished follows and does the state handling. Doing it
        // here too would restart a process that was killed while closing.
        qCCritical(screenPlayExternalProcess) << "Process crashed for app" << m_appID;
        break;
    case QProcess::Timedout:
        qCWarning(screenPlayExternalProcess) << "Process timeout for app" << m_appID;
        setState(ScreenPlay::ScreenPlayEnums::AppState::Timeout);
        handleTimeoutOrCrash();
        break;
    case QProcess::ReadError:
    case QProcess::WriteError:
    case QProcess::UnknownError:
        qCWarning(screenPlayExternalProcess) << "Process I/O or unknown error for app" << m_appID;
        setState(ScreenPlay::ScreenPlayEnums::AppState::ErrorOccurred);
        break;
    }
}

void ScreenPlayExternalProcess::processExit(int exitCode, QProcess::ExitStatus exitStatus)
{
    m_processWatchdog.stop();
    m_exitCode = exitCode;
    m_exitStatus = exitStatus;
    logStandardError();

    if (exitCode != 0 || exitStatus == QProcess::CrashExit) {
        qCWarning(screenPlayExternalProcess) << "Process" << m_processID << "of" << m_appID << "exited with code" << exitCode << exitStatus << exitReason();
    } else {
        qCInfo(screenPlayExternalProcess) << "Process" << m_processID << "of" << m_appID << "has exited";
    }
    handleProcessGone();
}

void ScreenPlayExternalProcess::setAppID(QString appID)
{
    if (m_appID == appID)
        return;
    m_appID = appID;
    emit appIDChanged(m_appID);
}

void ScreenPlayExternalProcess::setProcessID(qint64 processID)
{
    if (m_processID == processID)
        return;
    m_processID = processID;
    emit processIDChanged(m_processID);
}

void ScreenPlayExternalProcess::setIsConnected(bool isConnected)
{
    if (m_isConnected == isConnected)
        return;
    m_isConnected = isConnected;
    emit isConnectedChanged(m_isConnected);
}

void ScreenPlayExternalProcess::setState(ScreenPlay::ScreenPlayEnums::AppState state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(m_state);
}

void ScreenPlayExternalProcess::handleTimeoutOrCrash()
{
    // Stop timers to prevent further checks
    m_pingAliveTimer.stop();
    m_stabilityTimer.stop(); // Stop stability timer as process is no longer stable

    // Don't restart if we're in a closing state - this is intentional termination
    if (m_state == ScreenPlay::ScreenPlayEnums::AppState::Closing || m_state == ScreenPlay::ScreenPlayEnums::AppState::ClosingFailed || m_state == ScreenPlay::ScreenPlayEnums::AppState::ClosedGracefully) {
        qCDebug(screenPlayExternalProcess) << "Process" << m_appID << "is in closing state (" << static_cast<int>(m_state) << "), not attempting restart";
        return;
    }

    // Prevent multiple concurrent restart attempts
    if (m_isRestartingInProgress) {
        qCDebug(screenPlayExternalProcess) << "Restart already in progress for" << m_appID;
        return;
    }

    // Only attempt restart if we haven't exceeded max attempts
    if (m_retryCount < MAX_RESTART_ATTEMPTS) {
        m_isRestartingInProgress = true;
        qCInfo(screenPlayExternalProcess) << "Process" << m_appID << "failed, initiating restart attempt" << (m_retryCount + 1) << "of" << MAX_RESTART_ATTEMPTS;

        // Start restart delay timer
        m_restartDelayTimer.start(RESTART_DELAY_MS);
    } else {
        // Max attempts reached, emit failure signal with user-facing message
        m_isRestartingInProgress = false;

        // Create user-friendly error message with title and content type
        QString contentTitle = m_contentData.title().isEmpty()
            ? tr("Untitled Content")
            : m_contentData.title();
        QString contentTypeStr = ContentTypes::toString(m_contentData.type());

        QString errorMsg = tr("'%1' (%2) failed to restart after %3 attempts and has been stopped.")
                               .arg(contentTitle)
                               .arg(contentTypeStr)
                               .arg(MAX_RESTART_ATTEMPTS);
        if (const QString reason = exitReason(); !reason.isEmpty())
            errorMsg += " " + reason;

        qCCritical(screenPlayExternalProcess) << "Restart failed for" << m_appID << ":" << errorMsg;
        emit restartFailed(m_appID, errorMsg);
    }
}

bool ScreenPlayExternalProcess::attemptRestart()
{
    // Increment retry count at the start of actual restart attempt
    m_retryCount++;
    qCInfo(screenPlayExternalProcess) << "Attempting to restart process for appID:" << m_appID << "- Attempt" << m_retryCount << "of" << MAX_RESTART_ATTEMPTS;

    // A process that only lost its connection keeps running next to its
    // replacement unless it is killed first.
    terminate();

    // Reset connection state
    setIsConnected(false);
    m_connection.reset();

    // Attempt to restart
    bool success = start();

    if (success) {
        qCInfo(screenPlayExternalProcess) << "Successfully restarted process for appID:" << m_appID;
        // Don't reset retry count yet - wait for successful connection
        setState(ScreenPlay::ScreenPlayEnums::AppState::Starting);
    } else {
        qCWarning(screenPlayExternalProcess) << "Failed to restart process for appID:" << m_appID;
        setState(ScreenPlay::ScreenPlayEnums::AppState::StartingFailed);
    }

    // Reset the restart flag regardless of success/failure
    m_isRestartingInProgress = false;

    return success;
}

/*!
    \brief While the manager itself runs under chuck (--tester-port), every
           process it starts gets a chuck server of its own, so UI tests can
           drive the widget or wallpaper window directly. The OS picks a free
           port, which is handed over; the child binds it a moment later and
           nothing else on a test machine races for it.
*/
QStringList ScreenPlayExternalProcess::testerArguments()
{
    m_testerPort = 0;
    if (!m_globalVariables->childTesterEnabled())
        return { };
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)) {
        qWarning() << "Could not find a free port for the tester:" << probe.errorString();
        return { };
    }
    m_testerPort = probe.serverPort();
    probe.close();
    return { "--tester-port", QString::number(m_testerPort) };
}
}

#include "moc_screenplayexternalprocess.cpp"
