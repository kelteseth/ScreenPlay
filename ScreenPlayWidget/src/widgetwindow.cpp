// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "widgetwindow.h"

#include <algorithm>

#include <QDirIterator>
#include <QGuiApplication>
#include <QLoggingCategory>

#include "ScreenPlayCore/contenttypes.h"
#include "ScreenPlayCore/util.h"
#include "widgetintegration.h"

Q_LOGGING_CATEGORY(widgetWindow, "screenplay.widget.window")

namespace ScreenPlay {
/*!
    \module ScreenPlayWidget
    \title ScreenPlayWidget
    \brief Module for ScreenPlayWidget.
*/

/*!
    \class WidgetWindow
    \inmodule ScreenPlayWidget
    \brief  .
*/

WidgetWindow::WidgetWindow(
    const QString& projectPath,
    const QString& appID,
    const QString& type,
    const QPoint& position,
    const qint64 mainAppPID,
    std::shared_ptr<QQuickView> quickView,
    const bool debugMode)
    : QObject(nullptr)
    , m_quickView { quickView }
    , m_appID { appID }
    , m_position { position }
    , m_debugMode { debugMode }
{
    setMainAppPID(mainAppPID);

    // Every platform needs a different set of flags to end up as a frameless,
    // taskbar-less widget. WidgetIntegration picks the right one at build time.
    m_quickView->setFlags(m_quickView->flags() | WidgetIntegration::windowFlags());

    ScreenPlay::Util util;
    if (projectPath == "test") {
        setProjectSourceFileAbsolute({ "qrc:/qt/qml/ScreenPlayWidget/qml/Test.qml" });
        setType(ScreenPlay::ContentTypes::InstalledType::QMLWidget);
    } else {
        setProjectPath(projectPath);
        auto projectOpt = util.openJsonFileToObject(m_projectPath + "/project.json");
        if (!projectOpt.has_value()) {
            qCWarning(widgetWindow) << "Unable to parse project file!";
            return;
        }

        m_project = projectOpt.value();
        setProjectSourceFile(m_project.value("file").toString());
        setProjectSourceFileAbsolute(QUrl::fromLocalFile(m_projectPath + "/" + projectSourceFile()));

        if (auto typeOpt = util.getInstalledTypeFromString(m_project.value("type").toString())) {
            setType(typeOpt.value());
        } else {
            qCWarning(widgetWindow) << "Cannot parse Wallpaper type from value" << m_project.value("type");
        }
    }

    // Debug mode means we directly start the ScreenPlayWallpaper for easy debugging.
    // This means we do not have a running ScreenPlay instance to connect to.
    if (!m_debugMode) {
        m_sdk = std::make_unique<ScreenPlaySDK>(appID, type);
        m_sdk->setMainAppPID(mainAppPID);
        QObject::connect(m_sdk.get(), &ScreenPlaySDK::sdkDisconnected, this, [this]() {
            emit qmlExit();
            // The QML fade-out is what normally quits, but its animator never
            // runs in a window that was not shown yet, e.g. a widget removed
            // while it was still loading. Without this it would never exit.
            QTimer::singleShot(2000, this, &WidgetWindow::destroyThis);
        });
        QObject::connect(m_sdk.get(), &ScreenPlaySDK::incomingMessage, this, &WidgetWindow::messageReceived);
        sdk()->start();
        // Do not trigger position changed save reuqest on startup
        QTimer::singleShot(1000, this, [this]() {
            // We limit ourself to only update the position every 500ms!
            m_positionMessageLimiter.setInterval(500);

            QObject::connect(&m_positionMessageLimiter, &QTimer::timeout, this, &WidgetWindow::sendPositionUpdate);
            QObject::connect(m_quickView.get(), &QWindow::xChanged, this, [this]() { m_positionMessageLimiter.start(); });
            QObject::connect(m_quickView.get(), &QWindow::yChanged, this, [this]() { m_positionMessageLimiter.start(); });
            // The manager draws widgets at their real size on the Widgets page,
            // and the view only gets its size once the content has loaded.
            QObject::connect(m_quickView.get(), &QWindow::widthChanged, this, [this]() { m_positionMessageLimiter.start(); });
            QObject::connect(m_quickView.get(), &QWindow::heightChanged, this, [this]() { m_positionMessageLimiter.start(); });
            m_positionMessageLimiter.start();
        });
    }
}

void WidgetWindow::start()
{

    auto* guiAppInst = dynamic_cast<QGuiApplication*>(QGuiApplication::instance());
    m_quickView->engine()->addImportPath(guiAppInst->applicationDirPath() + "/qml");
    m_quickView->setResizeMode(QQuickView::ResizeMode::SizeViewToRootObject);
    m_quickView->loadFromModule("ScreenPlayWidget", "ScreenPlayWidgetMain");
    m_quickView->setColor(Qt::transparent);
    m_quickView->setPosition(m_position);

    setupLiveReloading();
}

void WidgetWindow::setSize(QSize size)
{
    m_quickView->setWidth(size.width());
    m_quickView->setHeight(size.height());
}

void WidgetWindow::destroyThis()
{
    sendCloseMessage();
    QCoreApplication::quit();
}

void WidgetWindow::messageReceived(const QString& key, const QString& value)
{
    // Edit mode is ours, not the widget's. Forwarding it would make the scene
    // try to assign an editMode property on the user's own root item.
    if (key == "theme") {
        setTheme(value);
        return;
    }
    if (key == "cornerRadius") {
        bool ok = false;
        const qreal radius = value.toDouble(&ok);
        if (!ok) {
            qCWarning(widgetWindow) << "Invalid corner radius" << value;
            return;
        }
        setCornerRadius(radius);
        return;
    }
    if (key == "editMode") {
        const bool enabled = value == "true";
        if (m_editMode != enabled) {
            m_editMode = enabled;
            emit editModeChanged(m_editMode);
        }
        // Leaving edit mode saves positions, so a drag still waiting out the
        // debounce has to be reported now or the stale position is saved.
        if (!enabled && m_positionMessageLimiter.isActive())
            sendPositionUpdate();
        return;
    }

    emit qmlSceneValueReceived(key, value);
}

void WidgetWindow::sendPositionUpdate()
{
    m_positionMessageLimiter.stop();
    if (!m_sdk || !m_sdk->isConnected())
        return;

    QJsonObject obj;
    obj.insert("messageType", "positionUpdate");
    obj.insert("positionX", m_quickView->x());
    obj.insert("positionY", m_quickView->y());
    obj.insert("width", m_quickView->width());
    obj.insert("height", m_quickView->height());
    m_sdk->sendMessage(obj);
}

void WidgetWindow::setPos(int xPos, int yPos)
{
    m_quickView->setPosition({ xPos, yPos });
}

void WidgetWindow::setClickPos(const QPoint& clickPos)
{
    m_clickPos = clickPos;
}

void WidgetWindow::setWidgetSize(const int with, const int height)
{
    m_quickView->setWidth(with);
    m_quickView->setHeight(height);
}

/*!
  \brief Turn the translucent backdrop behind the widget on or off. Does
         nothing on platforms without a system backdrop.
*/
void WidgetWindow::setBackdropEnabled(const bool enabled)
{
    m_backdropEnabled = enabled;
    WidgetIntegration::setBackdropEnabled(m_quickView.get(), enabled, m_cornerRadius);
}

/*!
  \brief Corner radius in logical pixels, shared by the QML (chrome and
         content clip) and the native backdrop so they always match. Follows
         the manager's widget corner setting while the widget runs.
*/
void WidgetWindow::setCornerRadius(qreal cornerRadius)
{
    cornerRadius = std::max<qreal>(0, cornerRadius);
    if (qFuzzyCompare(1 + m_cornerRadius, 1 + cornerRadius))
        return;
    m_cornerRadius = cornerRadius;
    if (m_backdropEnabled)
        WidgetIntegration::setBackdropEnabled(m_quickView.get(), true, m_cornerRadius);
    emit cornerRadiusChanged(m_cornerRadius);
}

/*!
  \brief Call the qml engine clearComponentCache. This function is used for
         refreshing wallpaper when the content has changed. For example this
         is needed for live editing when the content is chached.
*/
void WidgetWindow::clearComponentCache()
{
    m_quickView->engine()->clearComponentCache();
}

void WidgetWindow::show()
{
    m_quickView->show();

    // Must run after the window is mapped: showing it can reset the window
    // level and hand the native content view back to Qt.
    WidgetIntegration::applyNativeSetup(m_quickView.get());
    setBackdropEnabled(true);
}

void WidgetWindow::sendCloseMessage()
{
    // Send an explicit close message to let the main app know we're closing intentionally
    if (m_sdk && m_sdk->isConnected()) {
        QJsonObject closeMessage;
        closeMessage.insert("messageType", "widgetClose");
        m_sdk->sendMessage(closeMessage);
    }
}

qint64 WidgetWindow::mainAppPID() const
{
    return m_mainAppPID;
}

void WidgetWindow::setMainAppPID(qint64 mainAppPID)
{
    if (m_mainAppPID == mainAppPID)
        return;
    m_mainAppPID = mainAppPID;
    emit mainAppPIDChanged(m_mainAppPID);
}

void WidgetWindow::setupLiveReloading()
{
    QDirIterator projectFilesIter(projectPath(), { "*.qml", "*.html", "*.css", "*.js", "*.frag", "*.vert" }, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    m_fileSystemWatcher.addPath(projectPath());
    while (projectFilesIter.hasNext()) {
        m_fileSystemWatcher.addPath(projectFilesIter.next());
    }

    QObject::connect(&m_fileSystemWatcher, &QFileSystemWatcher::fileChanged, this, &WidgetWindow::clearComponentCache);
}
void WidgetWindow::setTheme(const QString& theme)
{
    if (theme != "Dark" && theme != "Light" && theme != "System") {
        qCWarning(widgetWindow) << "Unknown widget theme" << theme;
        return;
    }
    if (m_theme == theme)
        return;
    m_theme = theme;
    emit themeChanged(m_theme);
}
}
#include "moc_widgetwindow.cpp"
