// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlay/sdkconnection.h"
#include "ScreenPlayCore/util.h"

#include <QJsonDocument>
#include <QJsonValue>
#include <QLocalServer>
#include <QLoggingCategory>
#include <QTimer>
#include <QWebSocketServer>

Q_LOGGING_CATEGORY(sdkConnection, "screenplay.sdkconnection")

namespace ScreenPlay {

/*!
    \class ScreenPlay::SDKConnection
    \inmodule ScreenPlay
    \brief  Contains all connections to Wallpaper and Widgets.


*/

/*!
    \brief Constructor.
*/
ScreenPlay::SDKConnection::SDKConnection(QLocalSocket* socket, QObject* parent)
    : QObject(parent)
{
    m_socket = socket;

    connect(m_socket, &QLocalSocket::disconnected, this, &SDKConnection::disconnected);
    connect(m_socket, &QLocalSocket::readyRead, this, &SDKConnection::readyRead);
    connect(m_socket, &QLocalSocket::errorOccurred, this, [](QLocalSocket::LocalSocketError socketError) {
        qCInfo(sdkConnection) << "Localsocket error:" << socketError;
    });
}

/*!
    \brief Read incomming messages. Checks for types like:
    \list 1
        \li ping: Used to check if wallpaper is still alive
        \li appID: First message of an app must contain the ID to match it to our list of running apps
        \li command: Used mainly for requestRaise. This will get fired if the user tries to open a second ScreenPlay instance
        \li general Json object
    \endlist
*/
void ScreenPlay::SDKConnection::readyRead()
{
    // Local sockets are byte streams: frames arrive coalesced or split.
    // IpcFrameBuffer reassembles complete frames across readyRead calls.
    const QByteArray raw = m_socket->readAll();
    m_frameBuffer.append(std::string_view { raw.constData(), static_cast<std::size_t>(raw.size()) });
    const std::vector<std::string> frames = m_frameBuffer.takeFrames();
    for (const std::string& frame : frames) {
        const QString msg = QString::fromStdString(frame);
        if (msg == "ping") {
            emit pingAliveReceived();
            continue; // process remaining messages in the same packet
        }

        // The first message allways contains the appID
        if (msg.startsWith("appID=")) {
            QStringList args = msg.split(",");
            // Only use the first 32 chars for the appID
            QString appID = args.at(0);
            m_appID = appID.remove("appID=");

            bool typeFound = false;
            Util util;
            for (const QString& type : util.getAvailableTypes()) {
                if (msg.contains(type, Qt::CaseInsensitive)) {
                    m_type = type;
                    typeFound = true;
                    break;
                }
            }

            if (!typeFound) {
                qCCritical(sdkConnection) << "Wallpaper type not found. Expected: " << util.getAvailableTypes() << " got: " << msg;
            }

            qCInfo(sdkConnection) << "[2/4] SDKConnection parsed with type: " << m_type << " connected with AppID:" << m_appID;

            emit appConnected(this);

        } else if (msg.startsWith("command=")) {
            const QString command = msg.mid(QString("command=").length());
            if (command == "requestRaise") {
                qCInfo(sdkConnection) << "Another ScreenPlay instance requested this one to raise!";
                emit requestRaise();
            }
        } else if (msg.startsWith("{") && msg.endsWith("}")) {
            QJsonObject obj;
            QJsonParseError err { };
            QJsonDocument doc = QJsonDocument::fromJson(QByteArray { msg.toUtf8() }, &err);

            // Skip only the broken frame, not the remaining messages
            if (err.error != QJsonParseError::NoError) {
                qCWarning(sdkConnection) << "Dropping invalid JSON frame from" << m_appID << ":" << err.errorString();
                continue;
            }

            // Qt log output redirected from the wallpaper/widget process. It is
            // JSON-wrapped on the sender side so arbitrary log text (which may
            // contain ';', '{' or newlines) cannot corrupt the frame stream.
            const QJsonObject jsonObj = doc.object();
            if (jsonObj.contains("redirectedLog")) {
                logRedirectedMessage(jsonObj);
                continue;
            }

            emit jsonMessageReceived(jsonObj);

        } else {
            // qInfo() << "### Message from: " << m_appID << ": " << msg;
        }
    }
}

/*!
    \brief Writes a log message of the wallpaper or widget into the log of this
           app, with the level, category and source location it had there.
           A frame without those (the legacy form) is logged as info.
*/
void ScreenPlay::SDKConnection::logRedirectedMessage(const QJsonObject& frame) const
{
    const QByteArray category = frame.value("category").toString(sdkConnection().categoryName()).toUtf8();
    const QByteArray file = frame.value("file").toString().toUtf8();
    const QMessageLogger logger(file.isEmpty() ? nullptr : file.constData(), frame.value("line").toInt(), nullptr, category.constData());
    const QString sender = m_logName.isEmpty() ? m_appID : m_logName;
    const QString message = "[" + sender + "] " + frame.value("redirectedLog").toString();

    const QString level = frame.value("level").toString();
    if (level == "debug") {
        logger.debug().noquote() << message;
    } else if (level == "warning") {
        logger.warning().noquote() << message;
    } else if (level == "critical" || level == "fatal") {
        // Fatal is logged as critical: it ended the sender, not this app.
        logger.critical().noquote() << message;
    } else {
        logger.info().noquote() << message;
    }
}

/*!
    \brief Sends a message to the connected socket.
*/
bool ScreenPlay::SDKConnection::sendMessage(const QByteArray& message)
{
    if (!m_socket || m_socket->state() != QLocalSocket::ConnectedState) {
        qCWarning(sdkConnection) << "Unable to write to unconnected socket wit message: " << message;
        return false;
    }
    // No waitForBytesWritten here: it blocks the GUI thread (default 30s!)
    // when a wallpaper process hangs with a full pipe. JSON frames are
    // self-delimiting (see IpcFrameBuffer), so partial delivery across event
    // loop iterations is fine - flush() pushes what the pipe accepts now and
    // the event loop writes the rest.
    const qint64 written = m_socket->write(message);
    m_socket->flush();
    return written == message.size();
}

/*!
    \brief Closes the socket connection. Before it explicitly sends a quit command to make sure
           the wallpaper closes (fast).
*/
bool ScreenPlay::SDKConnection::close()
{
    if (!m_socket) {
        qCWarning(sdkConnection) << "Cannot close invalid socket.";
        return false;
    }
    QJsonObject obj;
    obj.insert("command", "quit");
    m_socket->write(QByteArray(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    m_socket->flush();

    qCInfo(sdkConnection) << "Close " << m_type << m_appID << m_socket->state();
    m_socket->disconnectFromServer();

    // disconnectFromServer() is asynchronous — the socket moves through ClosingState
    // before reaching UnconnectedState. Wait briefly so callers get an accurate
    // indication of the final state, but do not block indefinitely.
    if (m_socket->state() != QLocalSocket::UnconnectedState) {
        m_socket->waitForDisconnected(500);
    }
    m_socket->close();

    return m_socket->state() == QLocalSocket::UnconnectedState;
}
}

#include "moc_sdkconnection.cpp"
