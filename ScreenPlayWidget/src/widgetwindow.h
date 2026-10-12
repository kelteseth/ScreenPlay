// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDebug>
#include <QFile>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QPoint>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSharedPointer>
#include <QString>
#include <QWindow>
#include <QtQuick/QQuickView>
#include <QtQuick/QQuickWindow>

#include "ScreenPlayCore/contenttypes.h"
#include "ScreenPlaySDK/screenplaysdk.h"
#include <memory>

namespace ScreenPlay {
class WidgetWindow : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("cpp singleton")

public:
    explicit WidgetWindow(
        const QString& projectPath,
        const QString& appid,
        const QString& type,
        const QPoint& position,
        const qint64 mainAppPID,
        std::shared_ptr<QQuickView> quickView,
        const bool debugMode = false);
    void start();
    Q_PROPERTY(qint64 mainAppPID READ mainAppPID WRITE setMainAppPID NOTIFY mainAppPIDChanged FINAL)
    Q_PROPERTY(QString appID READ appID WRITE setAppID NOTIFY appIDChanged)
    Q_PROPERTY(QString projectPath READ projectPath WRITE setProjectPath NOTIFY projectPathChanged)
    Q_PROPERTY(QString projectSourceFile READ projectSourceFile WRITE setProjectSourceFile NOTIFY projectSourceFileChanged)
    Q_PROPERTY(QUrl projectSourceFileAbsolute READ projectSourceFileAbsolute WRITE setProjectSourceFileAbsolute NOTIFY projectSourceFileAbsoluteChanged)
    Q_PROPERTY(QPoint position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(ScreenPlay::ContentTypes::InstalledType type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(ScreenPlaySDK* sdk READ sdk WRITE setSdk NOTIFY sdkChanged)
    Q_PROPERTY(bool debugMode READ debugMode WRITE setDebugMode NOTIFY debugModeChanged)
    Q_PROPERTY(qreal cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY cornerRadiusChanged FINAL)
    // "Dark", "Light" or "System", the names of Settings::Theme in the manager.
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
    Q_PROPERTY(bool editMode READ editMode NOTIFY editModeChanged)

    QString appID() const { return m_appID; }
    QPoint position() const { return m_position; }
    const QString& projectPath() const { return m_projectPath; }
    ScreenPlay::ContentTypes::InstalledType type() const { return m_type; }
    const QString& projectSourceFile() const { return m_projectSourceFile; }
    const QUrl& projectSourceFileAbsolute() const { return m_projectSourceFileAbsolute; }
    ScreenPlaySDK* sdk() const { return m_sdk.get(); }
    bool debugMode() const { return m_debugMode; }
    qreal cornerRadius() const { return m_cornerRadius; }
    QString theme() const { return m_theme; }
    bool editMode() const { return m_editMode; }

    qint64 mainAppPID() const;
    void setMainAppPID(qint64 mainAppPID);

signals:
    void qmlExit();
    void reloadQML(const ScreenPlay::ContentTypes::InstalledType oldType);
    void appIDChanged(QString appID);
    void qmlSceneValueReceived(QString key, QString value);
    void positionChanged(QPoint position);
    void projectPathChanged(const QString& projectPath);
    void typeChanged(ScreenPlay::ContentTypes::InstalledType);
    void projectSourceFileChanged(const QString& projectSourceFile);
    void projectSourceFileAbsoluteChanged(const QUrl& projectSourceFileAbsolute);
    void sdkChanged(ScreenPlaySDK* sdk);
    void debugModeChanged(bool debugMode);

    void mainAppPIDChanged(qint64 mainAppPID);
    void editModeChanged(bool editMode);
    void cornerRadiusChanged(qreal cornerRadius);
    void themeChanged(const QString& theme);

public slots:
    void setSize(QSize size);
    void destroyThis();
    void messageReceived(const QString& key, const QString& value);
    void setPos(int xPos, int yPos);
    void setClickPos(const QPoint& clickPos);
    void setWidgetSize(const int with, const int height);
    void clearComponentCache();
    void show();
    void sendCloseMessage();

    void setAppID(QString appID)
    {
        if (m_appID == appID)
            return;

        m_appID = appID;
        emit appIDChanged(m_appID);
    }

    QPointF cursorPos() { return QCursor::pos(); }

    void setBackdropEnabled(const bool enabled);
    void setCornerRadius(qreal cornerRadius);
    void setTheme(const QString& theme);

    void setPosition(QPoint position)
    {
        if (m_position == position)
            return;

        m_position = position;
        emit positionChanged(m_position);
    }

    void setProjectPath(const QString& projectPath)
    {
        if (m_projectPath == projectPath)
            return;
        m_projectPath = projectPath;
        emit projectPathChanged(m_projectPath);
    }

    void setType(ScreenPlay::ContentTypes::InstalledType Type)
    {
        if (m_type == Type)
            return;
        m_type = Type;
        emit typeChanged(m_type);
    }

    void setProjectSourceFile(const QString& ProjectSourceFile)
    {
        if (m_projectSourceFile == ProjectSourceFile)
            return;
        m_projectSourceFile = ProjectSourceFile;
        emit projectSourceFileChanged(m_projectSourceFile);
    }

    void setProjectSourceFileAbsolute(const QUrl& projectSourceFileAbsolute)
    {
        if (m_projectSourceFileAbsolute == projectSourceFileAbsolute)
            return;
        m_projectSourceFileAbsolute = projectSourceFileAbsolute;
        emit projectSourceFileAbsoluteChanged(m_projectSourceFileAbsolute);
    }

    void setSdk(ScreenPlaySDK* sdk)
    {
        if (m_sdk.get() == sdk)
            return;
        m_sdk.reset(sdk);
        emit sdkChanged(sdk);
    }

    void setDebugMode(bool debugMode)
    {
        if (m_debugMode == debugMode)
            return;
        m_debugMode = debugMode;
        emit debugModeChanged(m_debugMode);
    }

private:
    void setupLiveReloading();
    void sendPositionUpdate();

private:
    std::shared_ptr<QQuickView> m_quickView;
    qint64 m_mainAppPID { 0 };
    QString m_appID;
    QString m_projectPath;
    QString m_projectSourceFile;
    QJsonObject m_project;
    QPoint m_clickPos = { 0, 0 };
    QPoint m_lastPos = { 0, 0 };
    QPoint m_position = { 0, 0 };
    std::unique_ptr<ScreenPlaySDK> m_sdk;
    QTimer m_positionMessageLimiter;
    ScreenPlay::ContentTypes::InstalledType m_type;
    QFileSystemWatcher m_fileSystemWatcher;
    QTimer m_liveReloadLimiter;
    QUrl m_projectSourceFileAbsolute;
    bool m_debugMode = false;
    bool m_editMode = false;
    bool m_backdropEnabled = false;
    qreal m_cornerRadius = 8.0;
    QString m_theme = "Dark";
};
}
