// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/screenplaymanager.h"
#include "ScreenPlay/contentusagestore.h"
#include "ScreenPlay/errormanager.h"
#include "ScreenPlay/screenplaywallpaper.h"
#include "ScreenPlay/widgetdata.h"
#include "ScreenPlayCore/ipcservername.h"
#include "ScreenPlayCore/projectfile.h"
#include "ScreenPlayCore/util.h"
#include "core/qcorothread.h"
#include "qcorotask.h"

#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QScopeGuard>
#include <QScreen>

Q_LOGGING_CATEGORY(screenPlayManager, "screenplay.manager")

namespace ScreenPlay {

/*!
    \class ScreenPlay::ScreenPlayManager
    \inmodule ScreenPlay
    \brief The ScreenPlayManager is used to manage multiple ScreenPlayWallpaper and ScreenPlayWidget.

    Creates and (indirectly) destroys Wallpaper and Widgets via opening and closing QLocalPipe connectons of the ScreenPlaySDK.
    Also responsible to set the current active wallpaper to the monitorListModel.
*/

/*!
  \brief Constructor that checks if another ScreenPlay instance is running via a localsocket. Starts a save timer
         to limit the amount of times to save. This is used for limiting slider small value save spam.
*/
ScreenPlayManager::ScreenPlayManager(
    QObject* parent)
    : QObject { parent }
{
    m_server = std::make_unique<QLocalServer>();
    QObject::connect(m_server.get(), &QLocalServer::newConnection, this, &ScreenPlayManager::newConnection);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::activeTimelineIndexChanged, this, &ScreenPlayManager::setActiveTimelineIndex);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::timelineSectionCountChanged, this, &ScreenPlayManager::timelineSectionCountChanged);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::requestSaveProfiles, this, &ScreenPlayManager::requestSaveProfiles);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::activeWallpaperCountChanged, this, &ScreenPlayManager::setActiveWallpaperCounter);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::notifyUiReloadTimelinePreviewImage, this, &ScreenPlayManager::notifyUiReloadTimelinePreviewImage);
    // runningWallpapers is computed on read; re-notify whenever anything that
    // feeds it can have changed (wallpaper connect/close, section add/remove,
    // active-section transition).
    QObject::connect(this, &ScreenPlayManager::activeWallpaperCounterChanged, this, &ScreenPlayManager::runningWallpapersChanged);
    QObject::connect(this, &ScreenPlayManager::activeWidgetsCounterChanged, this, &ScreenPlayManager::runningWidgetsChanged);
    QObject::connect(this, &ScreenPlayManager::activeTimelineIndexChanged, this, &ScreenPlayManager::runningWallpapersChanged);
    QObject::connect(this, &ScreenPlayManager::timelineSectionCountChanged, this, &ScreenPlayManager::runningWallpapersChanged);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::wallpaperAdded, this, &ScreenPlayManager::registerLink);
    QObject::connect(&m_screenPlayTimelineManager, &ScreenPlayTimelineManager::wallpaperRestartFailed, this, [this](const QString& appID, const QString& message) {
        // Ensure the main window is visible and raised so the user can see the error
        emit this->requestRaise();
        if (m_errorManager) {
            m_errorManager->displayError(message);
        }
    });

    QObject::connect(this, &ScreenPlayManager::selectedTimelineIndexChanged, &m_screenPlayTimelineManager, &ScreenPlayTimelineManager::setSelectedTimelineIndex);
    QObject::connect(this, &ScreenPlayManager::selectedTimelineIndexChanged, &m_screenPlayTimelineManager, &ScreenPlayTimelineManager::updateMonitorListModelData);

    m_server->setSocketOptions(QLocalServer::WorldAccessOption);
    const QString serverName = QString::fromStdString(ipcServerName());
    if (!m_server->listen(serverName)) {
        // A previous run may have left a stale socket file (crash or kill -9).
        // removeServer() unlinks it so we can bind again.
        QLocalServer::removeServer(serverName);
        if (!m_server->listen(serverName)) {
            qCCritical(screenPlayManager) << "Could not open Local Socket with the name" << serverName;
        }
    }

    // We limit the time we save via a Qtimer. This is because we can live update values like
    // volume to the wallpaper very fast. This would be very imperformant for HDD user, so
    // we limit ourself to m_saveLimiters interval below:
    m_saveLimiter.setInterval(1000);
    QObject::connect(&m_saveLimiter, &QTimer::timeout, this, &ScreenPlayManager::saveProfiles);
}

/*!
    \brief Inits this class instead of init in the constructor. This is because we need to check
           first if another ScreenPlay instance is running. If it is not the case we call this function.
*/
void ScreenPlayManager::init(
    const std::shared_ptr<GlobalVariables>& globalVariables,
    const std::shared_ptr<MonitorListModel>& mlm,
    const std::shared_ptr<Settings>& settings,
    const std::shared_ptr<ErrorManager>& errorManager,
    const std::shared_ptr<ContentUsageStore>& contentUsageStore)
{
    m_contentUsageStore = contentUsageStore;
    m_globalVariables = globalVariables;
    m_monitorListModel = mlm;
    m_settings = settings;
    m_errorManager = errorManager;

    m_screenPlayTimelineManager.setGlobalVariables(m_globalVariables);
    m_screenPlayTimelineManager.setSettings(m_settings);
    m_screenPlayTimelineManager.setMonitorListModel(m_monitorListModel);
    // A monitor reset rebuilds every entry from geometry alone, dropping the wallpaper data.
    QObject::connect(m_monitorListModel.get(), &MonitorListModel::monitorConfigurationChanged, this, [this]() {
        m_screenPlayTimelineManager.updateMonitorListModelData(m_screenPlayTimelineManager.selectedTimelineIndex());
    });
}

void ScreenPlayManager::loadProfilesOrDefaults()
{
    // Reset to default settings if we are unable to load
    // the existing one
    if (!loadProfiles()) {
        qCInfo(screenPlayManager) << "Reset default profiles.json at:" << m_globalVariables->localSettingsPath();
        m_settings->writeDefaultProfiles();
        // Writing the file alone leaves the timeline empty until the next start.
        if (!loadProfiles())
            qCCritical(screenPlayManager) << "Could not load the default profiles.json";
    }
}

/*!
    \brief Shutdown
*/
QCoro::Task<Result> ScreenPlayManager::shutdown()
{
    // Flush a pending debounced save while the widgets are still listed. If it
    // fired during the teardown below it would write an empty widget list.
    if (m_saveLimiter.isActive())
        saveProfiles();
    m_isShuttingDown = true;
    removeAllRunningWidgets(false);
    const auto result = co_await m_screenPlayTimelineManager.removeAllWallpaperFromActiveTimlineSections();
    co_return result;
}

/*!
    \brief Sets the wallpaper at a specific timeline.
*/
QCoro::QmlTask ScreenPlayManager::setWallpaperAtMonitorTimelineIndex(
    const QString& absoluteStoragePath,
    const QVector<int>& monitorIndex,
    const int timelineIndex,
    const QString& identifier,
    const bool saveToProfilesConfigFile)
{
    return QCoro::QmlTask(setWallpaperAtMonitorTimelineIndexTask(absoluteStoragePath, monitorIndex, timelineIndex, identifier, saveToProfilesConfigFile));
}

QCoro::Task<Result> ScreenPlayManager::setWallpaperAtMonitorTimelineIndexTask(
    QString absoluteStoragePath,
    QVector<int> monitorIndex,
    int timelineIndex,
    QString identifier,
    bool saveToProfilesConfigFile)
{
    const QString path = QUrl::fromUserInput(absoluteStoragePath).toLocalFile();

    if (path.isEmpty()) {
        Result result;
        result.setSuccess(false);
        result.setMessage("AbsolutePath to project is empty");
        co_return result;
    }

    // Load project data from project.json
    using namespace ScreenPlay;
    ProjectFile projectFile;
    projectFile.projectJsonFilePath = QFileInfo(path + "/project.json");
    if (!projectFile.init()) {
        Result result;
        result.setSuccess(false);
        result.setMessage(QString("Invalid project at %1").arg(path));
        co_return result;
    }

    WallpaperData wallpaperData;

    if (m_settings->startWallpaperMuted()) {
        wallpaperData.setVolume(0.0f);
    } else {
        wallpaperData.setVolume(1.0f);
    }

    // Set data from project file
    wallpaperData.setType(projectFile.type);
    wallpaperData.setAbsolutePath(path);
    wallpaperData.setPreviewImage(projectFile.preview);
    wallpaperData.setPreviewWebP(projectFile.previewWebP);
    wallpaperData.setPreviewGIF(projectFile.previewGIF);
    wallpaperData.setFile(projectFile.file);
    wallpaperData.setTitle(projectFile.title);
    wallpaperData.setMonitors(monitorIndex);
    wallpaperData.setFillMode(m_settings->videoFillMode());
    if (wallpaperData.absolutePath().isEmpty()) {
        const QString msg = QString("AbsolutePath to project is empty");
        Result result;
        result.setSuccess(false);
        result.setMessage(msg);
        co_return result;
    }

    if (timelineIndex < 0 || identifier.isEmpty()) {
        const QString msg = QString("Invalid timeline index %1 identifier %2")
                                .arg(QString::number(timelineIndex), identifier);
        Result result;
        result.setSuccess(false);
        result.setMessage(msg);
        co_return result;
    }

    Result result = co_await m_screenPlayTimelineManager.setWallpaperAtMonitorTimelineIndex(wallpaperData, timelineIndex, identifier, monitorIndex);
    if (!result.success()) {
        m_screenPlayTimelineManager.printTimelines();
        emit printQmlTimeline();
        co_return result;
    }
    // We do not start the wallpaper here, but let
    // ScreenPlayTimelineManager::checkActiveWallpaperTimeline decide
    // if the wallpaper
    if (saveToProfilesConfigFile) {
        requestSaveProfiles();
    }
    m_screenPlayTimelineManager.updateMonitorListModelData(timelineIndex);
    emit this->notifyUiReloadTimelinePreviewImage();
    co_return result;
}

/*!
  \brief Creates a ScreenPlayWidget object via a \a absoluteStoragePath and a \a preview image (relative path).
*/
bool ScreenPlayManager::startWidget(
    const QString& absoluteStoragePath,
    const QPoint& position,
    const QJsonObject& properties,
    const bool saveToProfilesConfigFile)
{
    auto saveToProfile = qScopeGuard([=, this] {
        // Do not save on app start
        if (saveToProfilesConfigFile) {
            requestSaveProfiles();
        }
    });

    const QString appID = Util().generateRandomString();
    const QString path = QUrl::fromUserInput(absoluteStoragePath).toLocalFile();

    if (path.isEmpty()) {
        qCWarning(screenPlayManager) << "Path is empty, Abort! Path: " << absoluteStoragePath;
        return false;
    }

    // Load project data from project.json
    using namespace ScreenPlay;
    ProjectFile projectFile;
    projectFile.projectJsonFilePath = QFileInfo(path + "/project.json");
    if (!projectFile.init()) {
        qCWarning(screenPlayManager) << "Invalid project at " << path;
        return false;
    }

    // Create WidgetData object from project file
    WidgetData widgetData;
    widgetData.setAbsolutePath(path);
    widgetData.setTitle(projectFile.title);
    widgetData.setPreviewImage(projectFile.preview);
    widgetData.setPreviewWebP(projectFile.previewWebP);
    widgetData.setPreviewGIF(projectFile.previewGIF);
    widgetData.setFile(projectFile.file);
    widgetData.setType(projectFile.type);
    widgetData.setPosition(position);

    // Use provided properties or load from project file
    if (!properties.isEmpty()) {
        widgetData.setProperties(properties);
    } else {
        // Load properties from project.json
        if (auto projectObj = Util().openJsonFileToObject(path + "/project.json")) {
            QJsonObject projectProperties = projectObj->value("properties").toObject();
            widgetData.setProperties(projectProperties);
        }
    }

    auto widget = std::make_shared<ScreenPlayWidget>(
        appID,
        m_globalVariables,
        widgetData,
        m_settings);

    // Before start(): the widget process can complete its handshake as soon
    // as it is running.
    registerLink(widget.get());

    QObject::connect(widget.get(), &ScreenPlayWidget::requestSave, this, [this]() {
        // A move or resize; the Widgets page follows it live.
        emit runningWidgetsChanged();
        // Outside edit mode a position only arrives as the flush that follows
        // "Finish", which is meant to be saved right away like the Finish itself.
        if (m_widgetsEditMode)
            requestSaveProfiles();
        else
            saveProfiles();
    });
    QObject::connect(widget.get(), &ScreenPlayWidget::requestClose, this, &ScreenPlayManager::removeWidget);
    QObject::connect(widget.get(), &ScreenPlayWidget::error, this, [this](const QString& message) {
        if (m_errorManager) {
            m_errorManager->displayError(message);
        }
    });
    QObject::connect(widget.get(), &ScreenPlayWidget::restartFailed, this, [this](const QString& appID, const QString& message) {
        qCInfo(screenPlayManager) << "Widget restartFailed received for" << appID << "- raising window and showing error popup";
        // Ensure the main window is visible and raised so the user can see the error
        emit this->requestRaise();
        if (m_errorManager) {
            m_errorManager->displayError(message);
        } else {
            qCCritical(screenPlayManager) << "No ErrorManager set - widget error cannot be shown to the user!";
        }
    });

    // Connect to state changes to automatically remove widgets that close gracefully
    QObject::connect(widget.get(), &ScreenPlayWidget::stateChanged, this, [this](ScreenPlay::ScreenPlayEnums::AppState state) {
        if (state == ScreenPlay::ScreenPlayEnums::AppState::ClosedGracefully) {
            auto* sender = qobject_cast<ScreenPlayWidget*>(QObject::sender());
            if (sender) {
                qCInfo(screenPlayManager) << "Widget" << sender->appID() << "closed gracefully, removing from manager";
                // Persist only a close the user asked for (the widget's own close
                // button). Shutdown must not rewrite profiles.json, or quitting
                // would wipe the widgets; close-all saves on its own.
                const bool byUser = sender->closedByUser();
                // Defer: this handler runs while the widget's stateChanged (and
                // often its SDKConnection's readyRead) is mid-emission. Removing
                // synchronously destroys the widget and its connection while
                // their signals are still on the stack - use-after-free.
                QTimer::singleShot(0, this, [this, appID = sender->appID(), byUser]() {
                    removeWidget(appID);
                    if (byUser)
                        requestSaveProfiles();
                });
            }
        }
    });
    if (!widget->start()) {
        return false;
    }
    setActiveWidgetsCounter(activeWidgetsCounter() + 1);
    m_screenPlayWidgets.append(widget);
    // Remembered now, sent once the widget's SDK connection is established.
    widget->setEditMode(m_widgetsEditMode);
    return true;
}

/*!
    \brief Removes all wallpaper entries in the profiles.json.
*/
QCoro::QmlTask ScreenPlayManager::removeAllRunningWallpapers(bool saveToProfile)
{
    return QCoro::QmlTask(removeAllRunningWallpapersTask(saveToProfile));
}

QCoro::Task<Result> ScreenPlayManager::removeAllRunningWallpapersTask(bool saveToProfile)
{
    Result result = co_await m_screenPlayTimelineManager.removeAllWallpaperFromActiveTimlineSections();
    if (!result.success()) {
        m_screenPlayTimelineManager.printTimelines();
        emit printQmlTimeline();
        Result errorResult;
        errorResult.setSuccess(false);
        errorResult.setMessage("Unable to remove all Wallpaper");
        co_return errorResult;
    }

    m_screenPlayTimelineManager.updateMonitorListModelData(m_screenPlayTimelineManager.activeTimelineIndex());
    emit this->notifyUiReloadTimelinePreviewImage();
    qCDebug(screenPlayManager) << "Task: removeAllWallpaperFromActiveTimlineSections" << result.success();
    if (saveToProfile)
        requestSaveProfiles();
    co_return result;
}

/*!
    \brief Removes all widgets and resets the activeWidgetCounter to 0.
*/
bool ScreenPlayManager::removeAllRunningWidgets(bool saveToProfile)
{
    if (m_screenPlayWidgets.empty()) {
        return false;
    }

    QStringList appIDs;
    // Do not remove items from the vector you iterate on.
    for (auto& client : m_screenPlayWidgets) {
        appIDs.append(client->appID());
    }

    for (const auto& appID : appIDs) {
        if (!removeWidget(appID)) {
            return false;
        }
    }

    if (saveToProfile)
        requestSaveProfiles();

    return true;
}

/*!
    \brief Removes a Wallpaper at the given monitor  \a timelineIndex, \a sectionIdentifier, and \a monitorIndex.
    Internally searches for a appID at the
    given monitor index and then closes the sdk connection, removes the entries in the
    monitor list model and decreases the active wallpaper counter property of ScreenPlayManager.
*/
QCoro::QmlTask ScreenPlayManager::removeWallpaperAt(int timelineIndex, QString sectionIdentifier, int monitorIndex)
{
    return QCoro::QmlTask(removeWallpaperAtTask(timelineIndex, sectionIdentifier, monitorIndex));
}

QCoro::Task<Result> ScreenPlayManager::removeWallpaperAtTask(int timelineIndex, QString sectionIdentifier, int monitorIndex)
{
    Result result = co_await m_screenPlayTimelineManager.removeWallpaperAt(timelineIndex, sectionIdentifier, monitorIndex);
    if (!result.success()) {
        qCWarning(screenPlayManager) << QString("Unable to remove wallpaper at timeline index: %1 at monitor index: %2")
                                            .arg(timelineIndex)
                                            .arg(monitorIndex);
        m_screenPlayTimelineManager.printTimelines();
        emit printQmlTimeline();
        co_return result;
    }
    m_screenPlayTimelineManager.updateMonitorListModelData(timelineIndex);
    emit this->notifyUiReloadTimelinePreviewImage();
    requestSaveProfiles();
    co_return result;
}

/*!
    \brief Request a spesific json profile to display in the active wallpaper popup on the right.
*/
bool ScreenPlayManager::projectSettingsAtMonitorIndex(
    const int monitorIndex,
    const int timelineIndex,
    const QString& sectionIdentifier)
{
    auto timelineSection = m_screenPlayTimelineManager.findTimelineSection(timelineIndex, sectionIdentifier);
    if (!timelineSection) {
        return false;
    }

    for (const auto& wallpaper : std::as_const(timelineSection->wallpaperList)) {
        if (wallpaper->monitors().contains(monitorIndex)) {
            m_projectSettingsListModel = wallpaper->getProjectSettingsListModel();
            emit projectSettingsListModelChanged(m_projectSettingsListModel.get());
            return true;
        }
    }
    return false;
}

/*!
  \brief Set a wallpaper \a value at a given \a monitorIndex, \a timelineIndex and \a sectionIdentifier.
*/
QCoro::QmlTask ScreenPlayManager::setValueAtMonitorTimelineIndex(
    const int monitorIndex,
    const int timelineIndex,
    const QString& sectionIdentifier,
    const QString& key,
    const QVariant& value,
    const QString& category)
{
    return QCoro::QmlTask(setValueAtMonitorTimelineIndexTask(monitorIndex, timelineIndex, sectionIdentifier, key, value, category));
}

QCoro::Task<Result> ScreenPlayManager::setValueAtMonitorTimelineIndexTask(
    int monitorIndex,
    int timelineIndex,
    QString sectionIdentifier,
    QString key,
    QVariant value,
    QString category)
{
    Result result = co_await m_screenPlayTimelineManager.setValueAtMonitorTimelineIndex(
        monitorIndex,
        timelineIndex,
        sectionIdentifier,
        key,
        value,
        category);
    if (!result.success()) {
        qCWarning(screenPlayManager) << QString("Unable to set Value at monitor %1 timeline index: %2")
                                            .arg(monitorIndex)
                                            .arg(timelineIndex);
        m_screenPlayTimelineManager.printTimelines();
        emit printQmlTimeline();
        co_return result;
    }
    requestSaveProfiles();
    co_return result;
}

/*!
  \brief Set a wallpaper \a fillmode at a given \a index and converts the qml enum (int)
         into the c++ enum class value.
*/
QCoro::QmlTask ScreenPlayManager::setWallpaperFillModeAtMonitorIndex(
    const int monitorIndex,
    const int timelineIndex,
    const QString sectionIdentifier,
    const int fillmode)
{
    const auto fillModeTyped = static_cast<Video::FillMode>(fillmode);
    const QString value = QVariant::fromValue<Video::FillMode>(fillModeTyped).toString();
    const QString key = "fillmode";
    qCDebug(screenPlayManager) << monitorIndex << timelineIndex << sectionIdentifier << fillmode << key << value;

    return setValueAtMonitorTimelineIndex(monitorIndex, timelineIndex, sectionIdentifier, key, value, "No property category");
}

/*!
  \brief Convenient function to set a \a value at a given \a index and \a key for all wallaper. For exmaple used to mute all wallpaper.
*/
bool ScreenPlayManager::setAllWallpaperValue(const QString& key, const QVariant& value)
{
    auto activeTimelineSection = m_screenPlayTimelineManager.findActiveWallpaperTimelineSection();
    if (!activeTimelineSection) {
        return false;
    }
    for (auto& wallpaper : activeTimelineSection->wallpaperList) {
        if (!wallpaper->setWallpaperValue(key, value, "", true))
            return false;
    }
    return true;
}

/*!
  \brief Returns \c a ScreenPlayWallpaper if successful, otherwhise \c std::nullopt.
         This function is only used in QML.
*/
WallpaperData ScreenPlayManager::getWallpaperData(const int monitorIndex,
    const int timelineIndex,
    const QString sectionIdentifier)
{
    auto timelineSection = m_screenPlayTimelineManager.findTimelineSection(
        timelineIndex,
        sectionIdentifier);
    if (!timelineSection) {
        return { };
    }
    for (const auto& wallpaperData : timelineSection->wallpaperData()) {
        if (wallpaperData.monitors().first() == monitorIndex) {
            // TODO COPY?
            return wallpaperData;
        }
    }
    return { };
}

/*!
  \brief We always handle the endTimeString, because it is the handle for the
         timeline. The last, default, timeline does not have a handle.
*/
bool ScreenPlayManager::moveTimelineAt(const int timelineIndex, const QString identifier, const float relativePosition, QString positionTimeString)
{
    return m_screenPlayTimelineManager.moveTimelineAt(timelineIndex, identifier, relativePosition, positionTimeString);
}

bool ScreenPlayManager::addTimelineAt(const int timelineIndex, const float reltiaveLinePosition, QString identifier)
{

    const bool success = m_screenPlayTimelineManager.addTimelineAt(timelineIndex, reltiaveLinePosition, identifier);
    return success;
}

QCoro::QmlTask ScreenPlayManager::removeAllTimlineSections()
{
    return QCoro::QmlTask(removeAllTimlineSectionsTask());
}

QCoro::Task<Result> ScreenPlayManager::removeAllTimlineSectionsTask()
{
    Result result = co_await m_screenPlayTimelineManager.removeAllTimlineSections();
    qCDebug(screenPlayManager) << "Task: removeAllTimlineSections" << result.success();
    if (result.success())
        requestSaveProfiles();
    co_return result;
}

QCoro::QmlTask ScreenPlayManager::removeTimelineAt(const int timelineIndex, const QString identifier)
{
    return QCoro::QmlTask(removeTimelineAtTask(timelineIndex, identifier));
}

QCoro::Task<Result> ScreenPlayManager::removeTimelineAtTask(int timelineIndex, QString identifier)
{
    Result result = co_await m_screenPlayTimelineManager.removeTimelineAt(timelineIndex, identifier);
    qCDebug(screenPlayManager) << "Task: removeTimelineAt" << result.success();
    if (result.success())
        requestSaveProfiles();
    co_return result;
}

/*!
  \brief Qml function to build our timeline on creation in qml.
*/
QJsonArray ScreenPlayManager::timelineSections()
{
    return m_screenPlayTimelineManager.timelineSections();
}

QJsonArray ScreenPlayManager::runningWallpapers() const
{
    return m_screenPlayTimelineManager.runningWallpapers();
}

QJsonArray ScreenPlayManager::runningWidgets() const
{
    QJsonArray widgets;
    for (const auto& widget : std::as_const(m_screenPlayWidgets))
        widgets.append(widget->overviewJson());
    return widgets;
}

/*!
    \brief Where a newly started widget should go: the first free cell of a
           grid along the right edge of the primary screen, filled top to
           bottom and then column by column to the left.
*/
QPoint ScreenPlayManager::nextWidgetPosition() const
{
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return { };
    const QRect area = screen->availableGeometry();
    // Fits most bundled widgets. A widget that has not reported its size yet
    // (it was started a moment ago) is assumed to fill a whole cell.
    const QSize cell { 380, 260 };
    constexpr int gap = 24;

    QList<QRect> taken;
    for (const auto& widget : std::as_const(m_screenPlayWidgets)) {
        const QJsonObject overview = widget->overviewJson();
        const QSize size { overview.value("width").toInt(), overview.value("height").toInt() };
        taken.append(QRect(widget->position(), size.isEmpty() ? cell : size));
    }

    for (int x = area.right() - gap - cell.width(); x >= area.left(); x -= cell.width() + gap) {
        for (int y = area.top() + gap; y + cell.height() <= area.bottom(); y += cell.height() + gap) {
            const QRect candidate { QPoint(x, y), cell };
            if (std::ranges::none_of(taken, [&candidate](const QRect& rect) { return rect.intersects(candidate); }))
                return candidate.topLeft();
        }
    }
    // The screen is full: stagger from the top right so a new widget is never
    // hidden exactly behind another one.
    const int offset = (static_cast<int>(m_screenPlayWidgets.size()) % 10) * gap;
    return { area.right() - gap - cell.width() - offset, area.top() + gap + offset };
}

/*!
    \brief Closes the widget \a appID and removes it from profiles.json.
*/
bool ScreenPlayManager::closeWidget(const QString& appID)
{
    if (!removeWidget(appID))
        return false;
    requestSaveProfiles();
    return true;
}

/*!
    \brief Points projectSettingsListModel at the settings of the widget
           \a appID. Returns \c false if it has none.
*/
bool ScreenPlayManager::projectSettingsForWidget(const QString& appID)
{
    const auto it = std::ranges::find_if(m_screenPlayWidgets, [&appID](const auto& widget) { return widget->appID() == appID; });
    if (it == m_screenPlayWidgets.end()) {
        qCWarning(screenPlayManager) << "No running widget" << appID;
        return false;
    }
    if (!(*it)->getProjectSettingsListModel())
        return false;
    m_projectSettingsListModel = (*it)->getProjectSettingsListModel();
    emit projectSettingsListModelChanged(m_projectSettingsListModel.get());
    return true;
}

/*!
    \brief Sets the setting \a key in \a category of the widget \a appID, sends
           it to the running widget and saves it.
*/
bool ScreenPlayManager::setWidgetValue(const QString& appID, const QString& key, const QVariant& value, const QString& category)
{
    const auto it = std::ranges::find_if(m_screenPlayWidgets, [&appID](const auto& widget) { return widget->appID() == appID; });
    if (it == m_screenPlayWidgets.end()) {
        qCWarning(screenPlayManager) << "No running widget" << appID;
        return false;
    }
    if (!(*it)->setWidgetValue(key, value, category))
        return false;
    // A setting can depend on another one, like the entities on the account.
    emit runningWidgetsChanged();
    requestSaveProfiles();
    return true;
}

void ScreenPlayManager::setWallpaperFrameStats(const bool visible)
{
    m_screenPlayTimelineManager.setWallpaperFrameStats(visible);
}

void ScreenPlayManager::setWallpaperFpsLimit(const int fps)
{
    m_screenPlayTimelineManager.setWallpaperFpsLimit(fps);
}

/*!
    \brief Registers \a link so newConnection() can route the socket its
           process opens back to it, and keeps the registry self-cleaning.
*/
void ScreenPlayManager::registerLink(ScreenPlayExternalProcess* link)
{
    if (!link || link->appID().isEmpty()) {
        qCWarning(screenPlayManager) << "Refusing to register a link without an appID";
        return;
    }

    const QString appID = link->appID();
    m_links.insert(appID, link);

    // The link outlives its individual connections (crash-restart reuses the
    // appID), so the entry is only dropped when the object itself goes away.
    QObject::connect(link, &QObject::destroyed, this, [this, appID]() {
        m_links.remove(appID);
        if (m_contentUsageStore)
            m_contentUsageStore->endSession(appID);
    });

    trackUsage(link);
}

/*!
    \brief Counts play time while the process of \a link is connected. Widgets
    never report the Active state, so this follows the connection, which works
    the same for wallpapers and widgets. A crash ends the session and the
    restart begins a new one.
*/
void ScreenPlayManager::trackUsage(ScreenPlayExternalProcess* link)
{
    if (!m_contentUsageStore)
        return;

    const auto beginSession = [this, link]() {
        m_contentUsageStore->beginSession(link->appID(), QFileInfo(link->absolutePath()).fileName());
    };
    QObject::connect(link, &ScreenPlayExternalProcess::isConnectedChanged, this, [this, link, beginSession](const bool isConnected) {
        if (isConnected)
            beginSession();
        else
            m_contentUsageStore->endSession(link->appID());
    });
    // A live replace swaps the content while the process stays connected.
    QObject::connect(link, &ScreenPlayExternalProcess::absolutePathChanged, this, [link, beginSession]() {
        if (link->isConnected())
            beginSession();
    });
}

/*!
    \brief Appends a new SDKConnection object shared_ptr to the m_clients list.
*/
void ScreenPlayManager::newConnection()
{
    qCInfo(screenPlayManager) << "[1/4] SDKConnection incomming";
    auto connection = std::make_unique<SDKConnection>(m_server->nextPendingConnection());
    QObject::connect(connection.get(), &SDKConnection::requestRaise, this, &ScreenPlayManager::requestRaise);

    // Prune clients that disconnect before ever sending their appID -
    // otherwise they accumulate in m_unconnectedClients forever (the socket
    // is world-accessible, so any local process can open a connection).
    // Deferred so we never destroy the SDKConnection while its own
    // disconnected signal is still mid-emission.
    QObject::connect(connection.get(), &SDKConnection::disconnected, this, [this, rawConnection = connection.get()]() {
        QTimer::singleShot(0, this, [this, rawConnection]() {
            std::erase_if(m_unconnectedClients, [rawConnection](const std::unique_ptr<SDKConnection>& client) {
                return client.get() == rawConnection;
            });
        });
    });

    // Only after we receive the first message with appID and type we can set the SDKConnection to the
    // ScreenPlayWallpaper or ScreenPlayWidgets class.
    QObject::connect(connection.get(), &SDKConnection::appConnected, this, [this](const SDKConnection* connection) {
        if (m_unconnectedClients.empty()) {
            qCWarning(screenPlayManager) << "Unable to match a connection. UnconnectedClients list is empty!";
            return;
        }

        std::unique_ptr<SDKConnection> matchingConnection;
        for (int i = 0; i < m_unconnectedClients.size(); ++i) {
            if (m_unconnectedClients.at(i).get() == connection) {
                matchingConnection = std::move(m_unconnectedClients.at(i));
                m_unconnectedClients.erase(m_unconnectedClients.begin() + i);
                break;
            }
        }

        if (!matchingConnection) {
            qCWarning(screenPlayManager) << "Unable to match a connection! Aborting!";
            return;
        }

        // One lookup for wallpapers and widgets alike. Deliberately does not
        // consult the timeline: which section is currently starting says
        // nothing about who owns this socket, and asking made late-connecting
        // wallpapers unroutable.
        const QString appID = matchingConnection->appID();
        if (auto link = m_links.value(appID, nullptr)) {
            qCInfo(screenPlayManager) << "[3/4] Matching" << ContentTypes::toString(link->type()) << "found for appID" << appID;
            link->setSDKConnection(std::move(matchingConnection));
            return;
        }

        qCWarning(screenPlayManager) << "No live wallpaper or widget for appID" << appID
                                     << "- dropping connection. Registered links:" << m_links.keys()
                                     << "m_unconnectedClients count:" << m_unconnectedClients.size();
    });
    m_unconnectedClients.push_back(std::move(connection));
}

void ScreenPlayManager::setActiveWallpaperCounter(int activeWallpaperCounter)
{
    if (m_activeWallpaperCounter == activeWallpaperCounter)
        return;

    m_activeWallpaperCounter = activeWallpaperCounter;
    emit activeWallpaperCounterChanged(m_activeWallpaperCounter);

    // Reset mute and pause state when no wallpapers are active
    if (m_activeWallpaperCounter == 0) {
        if (m_isMuted) {
            m_isMuted = false;
            emit isMutedChanged(m_isMuted);
        }
        if (m_isPaused) {
            m_isPaused = false;
            emit isPausedChanged(m_isPaused);
        }
    }
}

void ScreenPlayManager::setActiveWidgetsCounter(int activeWidgetsCounter)
{
    if (m_activeWidgetsCounter == activeWidgetsCounter)
        return;

    m_activeWidgetsCounter = activeWidgetsCounter;
    emit activeWidgetsCounterChanged(m_activeWidgetsCounter);
}

void ScreenPlayManager::setActiveTimelineIndex(int activeTimelineIndex)
{
    if (m_activeTimelineIndex == activeTimelineIndex)
        return;

    m_activeTimelineIndex = activeTimelineIndex;
    emit activeTimelineIndexChanged(m_activeTimelineIndex);
}

/*!
    \brief Removes a Widget from the given appID. Returns true on success.
*/
bool ScreenPlayManager::removeWidget(const QString& appID)
{
    m_screenPlayWidgets.erase(
        std::remove_if(
            m_screenPlayWidgets.begin(),
            m_screenPlayWidgets.end(),
            [this, appID](std::shared_ptr<ScreenPlayWidget>& widget) {
                if (widget->appID() != appID) {
                    qCInfo(screenPlayManager) << "No match " << widget->appID();
                    return false;
                }

                widget->close();

                qCInfo(screenPlayManager) << "Remove widget " << appID;

                setActiveWidgetsCounter(activeWidgetsCounter() - 1);

                return true;
            }),
        m_screenPlayWidgets.end());
    // The counter change above fired while the widget was still in the list.
    emit runningWidgetsChanged();

    if (activeWidgetsCounter() != m_screenPlayWidgets.length()) {
        qCWarning(screenPlayManager) << "activeWidgetsCounter value: " << activeWidgetsCounter()
                                     << "does not match m_screenPlayWidgets length:" << m_screenPlayWidgets.length();
        return false;
    }

    return true;
}

int ScreenPlayManager::activeTimelineIndex()
{
    std::shared_ptr<WallpaperTimelineSection> activeTimelineSection = m_screenPlayTimelineManager.findActiveWallpaperTimelineSection();
    if (!activeTimelineSection) {
        qCCritical(screenPlayManager) << "ActiveTimelineIndex failed, because no active timeline section was found";
        m_screenPlayTimelineManager.printTimelines();
        return -1;
    }
    return activeTimelineSection->index;
}

void ScreenPlayManager::requestSaveProfiles()
{
    if (m_isShuttingDown)
        return;
    m_saveLimiter.start();
}

/*!
    \brief Saves a given wallpaper \a newProfileObject to a \a profileName. We ignore the profileName argument
    because we currently only support one profile. Returns \c true if successfuly saved to profiles.json, otherwise \c false.
*/
bool ScreenPlayManager::saveProfiles()
{
    m_saveLimiter.stop();
    // Shutdown tears down widgets and wallpapers that must stay in the profile.
    if (m_isShuttingDown) {
        qCInfo(screenPlayManager) << "Skipping profile save during shutdown";
        return false;
    }

    QJsonArray timelineWallpaperList = m_screenPlayTimelineManager.timelineWallpaperList();

    QJsonArray widgetList { };
    for (const auto& activeWidget : std::as_const(m_screenPlayWidgets)) {
        widgetList.append(activeWidget->getActiveSettingsJson());
    }

    QJsonObject profileDefault;
    profileDefault.insert("widgets", widgetList);
    profileDefault.insert("timelineWallpaper", timelineWallpaperList);
    profileDefault.insert("name", "default");

    QJsonArray activeProfileList;
    activeProfileList.append(profileDefault);

    QJsonObject profile;
    profile.insert("version", m_settings->getProfilesVersion().toString());
    profile.insert("profiles", activeProfileList);

    if (m_util.writeJsonObjectToFile({ m_globalVariables->localSettingsPath().toString() + "/profiles.json" }, profile)) {
        emit profilesSaved();
        return true;
    }
    return false;
}

/*!
 \brief Loads all wallpaper from C:\Users\XXX\AppData\Local\ScreenPlay\ScreenPlay\profiles.json
        when the version number matches and starts the available wallpaper
*/
bool ScreenPlayManager::loadProfiles()
{
    const auto configObj = m_util.openJsonFileToObject(m_globalVariables->localSettingsPath().toString() + "/profiles.json");

    if (!configObj) {
        qCWarning(screenPlayManager) << "Could not load active profiles at path: " << m_globalVariables->localSettingsPath().toString() + "/profiles.json";
        if (m_errorManager) {
            m_errorManager->displayError("Could not load profiles.json file. Using default settings.");
        }
        return false;
    }
    std::optional<QVersionNumber> version = m_util.getVersionNumberFromString(configObj->value("version").toString());
    QVersionNumber requiredVersion = m_settings->getProfilesVersion();
    if (version && *version != requiredVersion) {
        qCWarning(screenPlayManager) << "Version missmatch fileVersion: " << version->toString() << "m_version: " << requiredVersion.toString();
        if (m_errorManager) {
            m_errorManager->displayError(QString("Profile version mismatch. Expected %1, found %2. Some settings may be reset.")
                    .arg(requiredVersion.toString(), version->toString()));
        }
        return false;
    }

    QJsonArray activeProfilesTmp = configObj->value("profiles").toArray();

    if (activeProfilesTmp.size() > 1) {
        qCWarning(screenPlayManager) << "We currently only support one profile!";
        return false;
    }

    bool containsInvalidData = false;
    bool hasTimelines = false;

    for (const QJsonValueRef profile : activeProfilesTmp) {

        // TODO right now we limit ourself to one default profile
        if (profile.toObject().value("name").toString() != "default")
            continue;

        for (QJsonValueRef timelineWallpaper : profile.toObject().value("timelineWallpaper").toArray()) {
            QJsonObject wallpaperObj = timelineWallpaper.toObject();
            auto result = m_screenPlayTimelineManager.addTimelineFromSettings(wallpaperObj);
            if (!result.has_value()) {
                QString errorMessage = QString("Failed to load timeline wallpaper: %1")
                                           .arg(ScreenPlayTimelineManager::timelineManagerErrorToString(result.error()));
                qCCritical(screenPlayManager) << "Unable to add wallpaper timeline:" << errorMessage;
                if (m_errorManager) {
                    m_errorManager->displayError(errorMessage);
                }
                containsInvalidData = true;
                continue;
            }
            hasTimelines = true;
        }

        for (const QJsonValueRef widget : profile.toObject().value("widgets").toArray()) {
            QJsonObject widgetObj = widget.toObject();
            if (!loadWidgetConfig(widgetObj)) {
                QString widgetPath = widgetObj.value("absolutePath").toString();
                QString errorMessage = QString("Failed to load widget from: %1").arg(widgetPath);
                qCWarning(screenPlayManager) << errorMessage;
                if (m_errorManager) {
                    m_errorManager->displayError(errorMessage);
                }
                containsInvalidData = true;
            }
        }
    }

    // Create default timeline if no timelines were loaded
    if (!hasTimelines) {
        qCInfo(screenPlayManager) << "No timelines found in profiles, creating default timeline";
        QJsonObject defaultTimelineObj;
        defaultTimelineObj.insert("startTime", "00:00:00");
        defaultTimelineObj.insert("endTime", "23:59:59");
        defaultTimelineObj.insert("wallpaper", QJsonArray());

        auto result = m_screenPlayTimelineManager.addTimelineFromSettings(defaultTimelineObj);
        if (!result.has_value()) {
            QString errorMessage = QString("Failed to create default timeline: %1")
                                       .arg(ScreenPlayTimelineManager::timelineManagerErrorToString(result.error()));
            qCCritical(screenPlayManager) << errorMessage;
            if (m_errorManager) {
                m_errorManager->displayError(errorMessage);
            }
            return false;
        }

        // Save the default timeline to profiles
        saveProfiles();
    } else if (m_screenPlayTimelineManager.repairTimelineSections()) {
        saveProfiles();
    }

    // This can happen if the user unplugs a wallpaper but it still exists
    // in the profiles.json. For this we save all profiles with now active
    // content.
    if (containsInvalidData) {
        if (m_errorManager) {
            m_errorManager->displayError("Some wallpapers or widgets from profiles.json could not be loaded. This may happen if files have been moved or monitors have been disconnected. The configuration will be updated automatically.");
        }
        saveProfiles();
    }
    // Always attempt startup so successfully loaded timelines run even when
    // some other entries (e.g. a missing widget) produced invalid data.
    m_screenPlayTimelineManager.startup();

    return true;
}

/*!
  \brief Loads a widget from C:\Users\XXX\AppData\Local\ScreenPlay\ScreenPlay\profiles.json
*/
bool ScreenPlayManager::loadWidgetConfig(const QJsonObject& widgetObj)
{
    if (widgetObj.empty())
        return false;

    const QString absolutePath = widgetObj.value("absolutePath").toString();
    const int positionX = widgetObj.value("positionX").toInt(0);
    const int positionY = widgetObj.value("positionY").toInt(0);
    const QPoint position { positionX, positionY };
    const QJsonObject properties = widgetObj.value("properties").toObject();

    const bool success = startWidget(absolutePath, position, properties, false);

    if (!success) {
        qCWarning(screenPlayManager) << "Unable to start Widget! " << position << absolutePath;
        return false;
    }
    return true;
}

void ScreenPlayManager::setSelectedTimelineIndex(int selectedTimelineIndex)
{
    // TODO ?
    // if (m_selectedTimelineIndex == selectedTimelineIndex)
    //     return;
    m_selectedTimelineIndex = selectedTimelineIndex;
    emit selectedTimelineIndexChanged(m_selectedTimelineIndex);
}

void ScreenPlayManager::setIsMuted(bool isMuted)
{
    if (m_isMuted == isMuted)
        return;

    m_isMuted = isMuted;
    setAllWallpaperValue("muted", isMuted ? "true" : "false");
    emit isMutedChanged(m_isMuted);
}

/*!
    \brief Put every running widget into edit mode, which is the only state in
           which a widget shows its drag bar. Widgets started later pick the
           mode up when they connect.
*/
/*!
    \brief Port of the chuck server inside the running widget whose content
           folder is \a folderName, so a UI test can connect to the widget's
           own window. 0 when no such widget runs or the manager is not under
           chuck.
*/
int ScreenPlayManager::widgetTesterPort(const QString& folderName) const
{
    for (const auto& widget : m_screenPlayWidgets) {
        if (QDir(widget->absolutePath()).dirName() == folderName)
            return widget->testerPort();
    }
    return 0;
}

/*!
    \brief Port of the chuck server inside the wallpaper currently shown on
           monitor \a monitorIndex. 0 when none runs there, it is a Godot
           wallpaper, or the manager is not under chuck.
*/
int ScreenPlayManager::wallpaperTesterPort(const int monitorIndex)
{
    const auto section = m_screenPlayTimelineManager.findActiveWallpaperTimelineSection();
    if (!section)
        return 0;
    const auto wallpaper = section->screenPlayWallpaperByMonitorIndex(monitorIndex);
    return wallpaper ? (*wallpaper)->testerPort() : 0;
}

void ScreenPlayManager::setWidgetsEditMode(bool widgetsEditMode)
{
    if (m_widgetsEditMode == widgetsEditMode)
        return;

    m_widgetsEditMode = widgetsEditMode;

    for (const auto& widget : m_screenPlayWidgets) {
        widget->setEditMode(m_widgetsEditMode);
    }

    emit widgetsEditModeChanged(m_widgetsEditMode);

    // Leaving edit mode is the "Save position" action, so flush the debounced
    // position save now instead of waiting out m_saveLimiter - otherwise a
    // force-kill right after the last drag could lose the final position.
    // With no widgets left there is no position to save.
    if (!m_widgetsEditMode && m_activeWidgetsCounter > 0)
        saveProfiles();
}

void ScreenPlayManager::setIsPaused(bool isPaused)
{
    if (m_isPaused == isPaused)
        return;

    m_isPaused = isPaused;
    setAllWallpaperValue("isPlaying", isPaused ? "false" : "true");
    emit isPausedChanged(m_isPaused);
}

ProjectSettingsListModel* ScreenPlayManager::projectSettingsListModel() const
{
    return m_projectSettingsListModel.get();
}

void ScreenPlayManager::setProjectSettingsListModel(ProjectSettingsListModel* newProjectSettingsListModel)
{
    if (m_projectSettingsListModel.get() == newProjectSettingsListModel)
        return;
    m_projectSettingsListModel.reset(newProjectSettingsListModel);
    emit projectSettingsListModelChanged(m_projectSettingsListModel.get());
}
}

#include "moc_screenplaymanager.cpp"
