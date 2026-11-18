// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlaySDK/screenplaysdk.h"
#include "ScreenPlayCore/ipcservername.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QLoggingCategory>
#include <QVariant>

#include <atomic>

Q_LOGGING_CATEGORY(screenPlaySDK, "screenplay.sdk")

/*!
    \module ScreenPlaySDK
    \title ScreenPlaySDK
    \brief Namespace for ScreenPlaySDK.
*/

// Static member – replaces the old file-scope global_sdkPtr.
// Only one ScreenPlaySDK instance per process is expected; the atomic
// makes the pointer safe to read from the message-handler thread.
std::atomic<ScreenPlaySDK*> ScreenPlaySDK::s_instance { nullptr };

// The handler that was installed before ours. It gets the messages that
// cannot be sent to the main app.
static std::atomic<QtMessageHandler> s_previousMessageHandler { nullptr };

/*!
    \class ScreenPlaySDK
    \inmodule ScreenPlaySDK
    \brief  .
*/

ScreenPlaySDK::ScreenPlaySDK(const QString& appID, const QString& type, QObject* parent)
    : QObject(parent)
    , m_type { type }
    , m_appID { appID }
{
}

void ScreenPlaySDK::start()
{
    // Redirect all Qt messages from this process to the main ScreenPlay app.
    s_instance.store(this, std::memory_order_release);
    s_previousMessageHandler.store(qInstallMessageHandler(ScreenPlaySDK::messageHandler), std::memory_order_release);

    connect(&m_socket, &QLocalSocket::connected, this, &ScreenPlaySDK::connected);
    connect(&m_socket, &QLocalSocket::disconnected, this, &ScreenPlaySDK::disconnected);
    connect(&m_socket, &QLocalSocket::readyRead, this, &ScreenPlaySDK::readyRead);
    connect(&m_socket, &QLocalSocket::errorOccurred, this, [this]() {
        disconnected();
    });

    m_socket.connectToServer(QString::fromStdString(ScreenPlay::ipcServerName()));
    if (!m_socket.waitForConnected(1000)) {
        qCWarning(screenPlaySDK) << "Unable to connect to ScreenPlay:" << m_socket.errorString();
        // disconnected() ignores a socket that never connected, but the
        // process still has to close: nothing else would ever end it.
        emit sdkDisconnected();
    }
}

ScreenPlaySDK::~ScreenPlaySDK()
{
    if (s_instance.load(std::memory_order_acquire) == this) {
        qInstallMessageHandler(s_previousMessageHandler.exchange(nullptr, std::memory_order_acq_rel));
        s_instance.store(nullptr, std::memory_order_release);
    }
    m_socket.disconnectFromServer();
}

void ScreenPlaySDK::sendMessage(const QJsonObject& obj)
{
    // Compact JSON frames are self-delimiting on the receiving side (brace
    // matching in IpcFrameBuffer), so back-to-back writes are safe and no
    // blocking waitForBytesWritten is needed.
    QJsonDocument doc(obj);
    m_socket.write({ doc.toJson(QJsonDocument::Compact) });
    m_socket.flush();
}

void ScreenPlaySDK::connected()
{
    if (m_appID.isEmpty() || m_type.isEmpty()) {
        qCCritical(screenPlaySDK) << "Unable to connect with empty appID/type:" << m_appID << m_type;
        disconnected();
        return;
    }

    QByteArray welcomeMessage = QString("appID=" + m_appID + "," + m_type + ";").toUtf8();
    m_socket.write(welcomeMessage);
    if (!m_socket.waitForBytesWritten()) {
        disconnected();
        return;
    }

    QObject::disconnect(&m_pingAliveTimer, &QTimer::timeout, this, &ScreenPlaySDK::pingAlive);
    QObject::connect(&m_pingAliveTimer, &QTimer::timeout, this, &ScreenPlaySDK::pingAlive);
    m_pingAliveTimer.start(1000);

    setIsConnected(true);
    emit sdkConnected();
}

void ScreenPlaySDK::disconnected()
{
    // Guard against multiple calls — socket errors, explicit disconnects, and
    // the QLocalSocket::disconnected signal can all race here.
    if (!m_isConnected)
        return;

    m_pingAliveTimer.stop();
    QObject::disconnect(&m_pingAliveTimer, &QTimer::timeout, this, &ScreenPlaySDK::pingAlive);
    setIsConnected(false);
    emit sdkDisconnected();
}

void ScreenPlaySDK::readyRead()
{
    // Frames can arrive coalesced ({...}{...}) or split across reads.
    // IpcFrameBuffer reassembles complete frames; JSON is self-delimiting.
    const QByteArray raw = m_socket.readAll();
    m_frameBuffer.append(std::string_view { raw.constData(), static_cast<std::size_t>(raw.size()) });
    const std::vector<std::string> frames = m_frameBuffer.takeFrames();

    for (const std::string& frame : frames) {
        const QString msg = QString::fromStdString(frame);
        if (msg.isEmpty())
            continue;

        // Try to parse as JSON first (commands from the main app arrive as JSON).
        QJsonParseError err { };
        auto doc = QJsonDocument::fromJson(msg.toUtf8(), &err);

        if (err.error != QJsonParseError::NoError) {
            // Not JSON — might be a plain-text frame we don't understand.
            emit incomingMessageError(err.errorString());
            continue;
        }

        QJsonObject obj = doc.object();

        // Handle "quit" command
        if (obj.value("command").toString() == "quit") {
            disconnected();
            return;
        }

        // Handle "replace" command
        if (obj.value("command").toString() == "replace") {
            const QString type = obj.value("type").toString();
            const QString fillMode = obj.value("fillMode").toString();
            const QString absolutePath = obj.value("absolutePath").toString();
            const QString file = obj.value("file").toString();
            const QJsonObject properties = obj.value("properties").toObject();
            const bool checkWallpaperVisible = obj.value("checkWallpaperVisible").toBool();
            const int fpsLimit = obj.value("fpsLimit").toInt(0);

            if (type.isEmpty()
                || fillMode.isEmpty()
                || absolutePath.isEmpty()
                || file.isEmpty()
                || !obj.contains("volume")) {
                qCWarning(screenPlaySDK) << "Command replace with incomplete message received:"
                                         << type << fillMode << absolutePath << file;
                continue;
            }

            bool volumeParsedOK = false;
            float volumeParsed = obj.value("volume").toVariant().toFloat(&volumeParsedOK);
            if (!volumeParsedOK) {
                qCWarning(screenPlaySDK) << "Command replace contained unparseable volume, defaulting to 1.0";
                volumeParsed = 1.0f;
            } else if (volumeParsed < 0.0f || volumeParsed > 1.0f) {
                qCWarning(screenPlaySDK) << "Command replace contained out-of-range volume value:" << volumeParsed;
                volumeParsed = qBound(0.0f, volumeParsed, 1.0f);
            }

            qCInfo(screenPlaySDK) << type << fillMode << volumeParsed
                                  << absolutePath << file << properties;

            emit replaceWallpaper(
                absolutePath,
                file,
                volumeParsed,
                fillMode,
                type,
                checkWallpaperVisible,
                fpsLimit,
                properties);
            continue;
        }

        // Generic key-value messages. A list setting arrives as a JSON array,
        // which QVariant::toString() would turn into an empty string.
        for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
            const QJsonValue value = it.value();
            if (value.isArray())
                emit incomingMessage(it.key(), QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact)));
            else
                emit incomingMessage(it.key(), value.toVariant().toString());
        }
    }
}

bool ScreenPlaySDK::redirectMessage(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    if (!isConnected())
        return false;
    // Wrap the raw log text in a JSON frame. Log output is arbitrary text -
    // unframed it can contain ';', '{' or newlines and would corrupt the
    // shared frame stream (e.g. swallow a ping). JSON escaping makes it safe;
    // the main app unwraps "redirectedLog" frames in SDKConnection::readyRead.
    QString level;
    switch (type) {
    case QtDebugMsg:
        level = QStringLiteral("debug");
        break;
    case QtInfoMsg:
        level = QStringLiteral("info");
        break;
    case QtWarningMsg:
        level = QStringLiteral("warning");
        break;
    case QtCriticalMsg:
        level = QStringLiteral("critical");
        break;
    case QtFatalMsg:
        level = QStringLiteral("fatal");
        break;
    }
    QJsonObject frame {
        { QStringLiteral("redirectedLog"), msg },
        { QStringLiteral("level"), level },
        { QStringLiteral("line"), context.line },
    };
    if (context.category)
        frame.insert(QStringLiteral("category"), QString::fromUtf8(context.category));
    if (context.file)
        frame.insert(QStringLiteral("file"), QString::fromUtf8(context.file));
    const QByteArray data = QJsonDocument(frame).toJson(QJsonDocument::Compact);
    const bool sent = m_socket.write(data) == data.size();
    m_socket.flush();
    return sent;
}

void ScreenPlaySDK::pingAlive()
{
    m_socket.write("ping;");
    if (!m_socket.waitForBytesWritten(500)) {
        qCInfo(screenPlaySDK) << "Cannot ping to main application. Closing!";
        // Go through disconnected() so m_isConnected is reset consistently
        // before sdkDisconnected is emitted.
        disconnected();
        return;
    }

    if (m_socket.state() != QLocalSocket::ConnectedState) {
        qCInfo(screenPlaySDK) << "Socket no longer connected. Closing!";
        disconnected();
        return;
    }

    if (m_mainAppPID != 0) {
        std::optional<bool> running = m_processManager.isRunning(m_mainAppPID);
        if (running.has_value()) {
            const bool isMainAppRunning = running.value();
            if (isMainAppRunning)
                return;
        }
        disconnected();
    }
}

/*!
    \brief Installed via qInstallMessageHandler to redirect all Qt log output
    from this wallpaper/widget process to the main ScreenPlay application.

    IMPORTANT: This function must NOT use qCDebug / qCWarning / qCInfo / etc.
    because those macros call back into the installed message handler, causing
    infinite recursion.

    The main app writes the only log file. A message that cannot be sent,
    because this process is not connected yet or no longer, goes to the handler
    that was installed before, so it is not lost. A fatal message always does:
    the process aborts before the socket is sure to have delivered it.
*/
void ScreenPlaySDK::messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    // Re-entrancy guard — in case the socket write or the previous handler trigger
    // another Qt message (should not happen, but defence in depth).
    static thread_local bool inHandler = false;
    if (inHandler)
        return;
    inHandler = true;

    auto* sdk = s_instance.load(std::memory_order_acquire);
    const bool sent = sdk && sdk->redirectMessage(type, context, msg);

    if (!sent || type == QtFatalMsg) {
        if (const QtMessageHandler previous = s_previousMessageHandler.load(std::memory_order_acquire))
            previous(type, context, msg);
    }

    inHandler = false;
}

void ScreenPlaySDK::setType(const QString& type)
{
    if (m_type == type)
        return;
    m_type = type;
    emit typeChanged(m_type);
}

void ScreenPlaySDK::setIsConnected(bool isConnected)
{
    if (m_isConnected == isConnected)
        return;
    m_isConnected = isConnected;
    emit isConnectedChanged(m_isConnected);
}

void ScreenPlaySDK::setAppID(const QString& appID)
{
    if (m_appID == appID)
        return;
    m_appID = appID;
    emit appIDChanged(m_appID);
}

qint64 ScreenPlaySDK::mainAppPID() const
{
    return m_mainAppPID;
}

void ScreenPlaySDK::setMainAppPID(qint64 mainAppPID)
{
    if (m_mainAppPID == mainAppPID)
        return;
    m_mainAppPID = mainAppPID;
    emit mainAppPIDChanged(m_mainAppPID);
}
