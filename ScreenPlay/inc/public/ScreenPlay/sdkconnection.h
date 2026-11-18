// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include "ScreenPlayCore/ipcframebuffer.h"

#include <QJsonObject>
#include <QLocalSocket>
#include <QObject>
#include <QString>
#include <QVector>

namespace ScreenPlay {

/*!
    \class SDKConnection
    \brief

*/

class SDKConnection : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString appID READ appID WRITE setAppID NOTIFY appIDChanged)
    Q_PROPERTY(QString type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(QVector<int> monitor READ monitor WRITE setMonitor NOTIFY monitorChanged)

public:
    /*!
        SDKConnection.
    */
    explicit SDKConnection(QLocalSocket* socket, QObject* parent = nullptr);

    QString appID() const { return m_appID; }
    QLocalSocket* socket() const { return m_socket; }
    QVector<int> monitor() const { return m_monitor; }
    QString type() const { return m_type; }

    // Name this connection's redirected log messages are tagged with. The
    // appID alone is a random string nobody can match to a widget.
    void setLogName(const QString& logName) { m_logName = logName; }

signals:
    void disconnected();
    void requestCloseAt(int at);
    void appIDChanged(QString appID);
    void monitorChanged(QVector<int> monitor);
    void typeChanged(QString type);
    void requestRaise();
    void appConnected(const ScreenPlay::SDKConnection* connection);
    void jsonMessageReceived(const QJsonObject obj);
    void pingAliveReceived();

public slots:
    void readyRead();
    bool sendMessage(const QByteArray& message);
    bool close();

    void setAppID(QString appID)
    {
        if (m_appID == appID)
            return;

        m_appID = appID;
        emit appIDChanged(m_appID);
    }

    void setMonitor(QVector<int> monitor)
    {
        if (m_monitor == monitor)
            return;

        m_monitor = monitor;
        emit monitorChanged(m_monitor);
    }

    void setType(QString type)
    {
        if (m_type == type)
            return;

        m_type = type;
        emit typeChanged(m_type);
    }

private:
    void logRedirectedMessage(const QJsonObject& frame) const;

private:
    QLocalSocket* m_socket { nullptr };
    QString m_appID;
    QString m_logName;
    QVector<int> m_monitor;
    QString m_type;
    IpcFrameBuffer m_frameBuffer;
};
}
