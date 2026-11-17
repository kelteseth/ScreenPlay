// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlay/screenplaywidget.h"
#include "ScreenPlayCore/util.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonDocument>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(screenPlayWidget, "screenplay.screenplaywidget")

namespace ScreenPlay {

/*!
    \brief The settings in \a properties from project.json, with the values
           from \a saved where the same setting with the same type was saved.
*/
static QJsonObject withSavedValues(QJsonObject properties, const QJsonObject& saved)
{
    for (auto category = properties.begin(); category != properties.end(); ++category) {
        QJsonObject settings = category.value().toObject();
        const QJsonObject savedSettings = saved.value(category.key()).toObject();
        for (auto setting = settings.begin(); setting != settings.end(); ++setting) {
            QJsonObject merged = setting.value().toObject();
            const QJsonObject savedSetting = savedSettings.value(setting.key()).toObject();
            if (!savedSetting.contains("value") || savedSetting.value("type") != merged.value("type"))
                continue;
            merged.insert("value", savedSetting.value("value"));
            setting.value() = merged;
        }
        category.value() = settings;
    }
    return properties;
}

ScreenPlayWidget::ScreenPlayWidget(
    const QString& appID,
    const std::shared_ptr<GlobalVariables>& globalVariables,
    const WidgetData& widgetData,
    const std::shared_ptr<Settings>& settings,
    QObject* parent)
    : ScreenPlayExternalProcess(appID, globalVariables, widgetData, parent)
    , m_widgetData(widgetData)
    , m_settings(settings)
{
    // project.json decides which settings there are, so one added or changed
    // after this widget was saved still shows up.
    QJsonObject projectSettingsListModelProperties = widgetData.properties();
    if (auto obj = Util().openJsonFileToObject(widgetData.absolutePath() + "/project.json"))
        projectSettingsListModelProperties = withSavedValues(obj->value("properties").toObject(), widgetData.properties());

    if (!projectSettingsListModelProperties.isEmpty()) {
        m_projectSettingsListModel = std::make_shared<ProjectSettingsListModel>();
        m_projectSettingsListModel->init(m_widgetData.type(), projectSettingsListModelProperties);
    }

    m_appArgumentsList = QStringList {
        "--projectpath", m_widgetData.absolutePath(),
        "--appID", m_appID,
        "--type", QVariant::fromValue(m_widgetData.type()).toString(),
        "--posX", QString::number(m_widgetData.position().x()),
        "--posY", QString::number(m_widgetData.position().y()),
        "--mainapppid", QString::number(m_processManager.getCurrentPID()),
        "--anonymoustelemetry", m_settings->anonymousTelemetry() ? "true" : "false",
        "--cornerradius", QString::number(m_settings->widgetCornerRadius()),
        "--theme", QVariant::fromValue(m_settings->widgetTheme()).toString()
    };

    QObject::connect(m_settings.get(), &Settings::widgetCornerRadiusChanged, this, &ScreenPlayWidget::sendCornerRadius);
    QObject::connect(m_settings.get(), &Settings::widgetThemeChanged, this, &ScreenPlayWidget::sendTheme);
}

bool ScreenPlayWidget::start()
{
    const bool success = startProcess(m_globalVariables->widgetExecutablePath().toString(), m_appArgumentsList + testerArguments());
    qInfo() << "Starting ScreenPlayWidget:" << (success ? "success" : "failed!");

    if (!success) {
        emit error(QString("Could not start Widget: " + m_process->errorString()));
        return false;
    }
    return success;
}

QCoro::Task<Result> ScreenPlayWidget::close()
{
    setState(ScreenPlay::ScreenPlayEnums::AppState::Closing);
    m_pingAliveTimer.stop();
    m_stabilityTimer.stop();

    if (!m_connection) {
        // Never connected - the process may still be running.
        // Kill it so it does not linger as an orphan.
        qCritical() << "Cannot request quit, widget never connected - terminating process" << m_processID;
        terminate();
        co_return Result { true, { }, "Widget was never connected" };
    }

    if (!m_connection->close()) {
        qWarning() << "Could not deliver quit command to widget" << m_appID << "- force-terminating";
        if (!terminate())
            co_return Result { false, { }, "Failed to close widget connection and could not terminate its process" };
    }

    co_return Result { true, { }, "Widget closed successfully" };
}

/*!
    \brief Tell the widget process to show or hide its drag chrome. The value is
           remembered so a widget that is not connected yet still receives it
           once its SDK connection is up.
*/
bool ScreenPlayWidget::setEditMode(const bool editMode)
{
    m_editMode = editMode;
    return sendEditMode();
}

/*!
    \brief The widget SDK forwards unknown JSON as generic key-value messages,
           so edit mode needs no dedicated command.
*/
bool ScreenPlayWidget::sendEditMode()
{
    if (!m_connection)
        return false;

    QJsonObject obj;
    obj.insert("editMode", m_editMode);
    return m_connection->sendMessage(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

/*!
    \brief Sets the widget property \a key from the \c properties of its
           project.json, sends it to the running widget and keeps it for
           profiles.json. Returns \c false if the widget has no such setting.
*/
bool ScreenPlayWidget::setWidgetValue(const QString& key, const QVariant& value, const QString& category)
{
    if (!m_projectSettingsListModel) {
        qCWarning(screenPlayWidget) << "Widget" << m_appID << "has no settings";
        return false;
    }
    const QJsonValue jsonValue = QJsonValue::fromVariant(value);
    if (!m_projectSettingsListModel->setValue(category, key, jsonValue))
        return false;
    sendValue(key, jsonValue);
    return true;
}

bool ScreenPlayWidget::sendValue(const QString& key, const QJsonValue& value)
{
    if (!m_connection)
        return false;

    QJsonObject obj;
    obj.insert(key, value);
    return m_connection->sendMessage(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void ScreenPlayWidget::syncAllProperties()
{
    if (!m_projectSettingsListModel)
        return;
    const QJsonObject properties = m_projectSettingsListModel->getActiveSettingsJson();
    for (auto category = properties.constBegin(); category != properties.constEnd(); ++category) {
        const QJsonObject settings = category.value().toObject();
        for (auto setting = settings.constBegin(); setting != settings.constEnd(); ++setting)
            sendValue(setting.key(), setting.value().toObject().value("value"));
    }
}

bool ScreenPlayWidget::sendCornerRadius()
{
    if (!m_connection)
        return false;

    QJsonObject obj;
    obj.insert("cornerRadius", m_settings->widgetCornerRadius());
    return m_connection->sendMessage(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

bool ScreenPlayWidget::sendTheme()
{
    if (!m_connection)
        return false;

    QJsonObject obj;
    obj.insert("theme", QVariant::fromValue(m_settings->widgetTheme()).toString());
    return m_connection->sendMessage(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void ScreenPlayWidget::setupSDKConnection()
{
    ScreenPlayExternalProcess::setupSDKConnection();

    if (!m_connection) {
        return;
    }

    qInfo() << "[3/3] SDKConnected (Widget) saved!";

    // A widget started while edit mode is already on must come up with its
    // drag bar visible.
    if (m_editMode)
        sendEditMode();
    // The start argument can be stale if the setting moved while the
    // process was still starting up.
    sendCornerRadius();
    sendTheme();
    syncAllProperties();

    QObject::connect(m_connection.get(), &SDKConnection::jsonMessageReceived, this, [this](const QJsonObject obj) {
        if (obj.value("messageType") == "positionUpdate") {
            setPosition({ obj.value("positionX").toInt(0), obj.value("positionY").toInt(0) });
            const QSize size { obj.value("width").toInt(0), obj.value("height").toInt(0) };
            if (!size.isEmpty())
                m_widgetData.setSize(size);
            emit requestSave();
            return;
        }

        if (obj.value("messageType") == "widgetClose") {
            qInfo() << "Widget" << m_appID << "is closing intentionally";
            // The user closed this single widget, so the removal must be
            // persisted (see the ClosedGracefully handler in ScreenPlayManager).
            m_closedByUser = true;
            // Stop the ping timer and stability timer to prevent restart attempts
            m_pingAliveTimer.stop();
            m_stabilityTimer.stop();
            // Set state to gracefully closed to prevent restart logic
            setState(ScreenPlay::ScreenPlayEnums::AppState::ClosedGracefully);
            return;
        }
    });

    QObject::connect(m_connection.get(), &SDKConnection::pingAliveReceived, this, [this]() {
        startPingAliveTimer();
        const std::optional<bool> running = m_processManager.isRunning(m_processID);
        // nullopt means the PID itself is invalid; a contained `false` means
        // the process exited. Both are a dead widget.
        if (!running.value_or(false)) {
            qInfo() << "Widget process" << m_processID << "is gone (pid valid:" << running.has_value() << ")";
            handleTimeoutOrCrash();
        }
    });
    // The timeout handler lives in onPingAliveTimeout() (connected once in
    // the base constructor); the base setupSDKConnection() starts the timer
    // after its grace period.
}

/*!
    \brief No ping arrived for a full interval. A process that is gone is
           restarted. One that is still running hangs, and is killed before
           its replacement starts.
*/
void ScreenPlayWidget::onPingAliveTimeout()
{
    if (!m_processManager.isRunning(m_processID).value_or(false)) {
        qCInfo(screenPlayWidget) << "Widget process" << m_processID << "of" << m_appID << "is gone";
        handleTimeoutOrCrash();
        return;
    }

    qCWarning(screenPlayWidget) << "Widget" << m_appID << "sent no ping for" << m_pingAliveTimer.interval() << "ms, it hangs. Terminating process" << m_processID;
    // Dropped first, so the disconnect that follows the kill does not report a
    // second failure.
    m_connection.reset();
    setIsConnected(false);
    terminate();
    setState(ScreenPlay::ScreenPlayEnums::AppState::Timeout);
    handleTimeoutOrCrash();
}

QJsonObject ScreenPlayWidget::getActiveSettingsJson()
{
    QJsonObject obj;

    if (m_projectSettingsListModel) {
        auto properties = m_projectSettingsListModel->getActiveSettingsJson();
        if (!properties.isEmpty())
            obj.insert("properties", properties);
    }

    obj.insert("previewImage", m_widgetData.previewImage());
    obj.insert("absolutePath", m_widgetData.absolutePath());
    obj.insert("positionX", m_widgetData.position().x());
    obj.insert("positionY", m_widgetData.position().y());
    obj.insert("type", QVariant::fromValue(m_widgetData.type()).toString());
    return obj;
}

/*!
    \brief The saved settings plus what the Widgets page needs to find and draw
           the running widget. Not written to profiles.json.
*/
QJsonObject ScreenPlayWidget::overviewJson()
{
    QJsonObject obj = getActiveSettingsJson();
    obj.insert("appID", appID());
    obj.insert("title", m_widgetData.title());
    obj.insert("width", m_widgetData.size().width());
    obj.insert("height", m_widgetData.size().height());
    obj.insert("hasSettings", m_projectSettingsListModel != nullptr);
    return obj;
}

void ScreenPlayWidget::setPosition(QPoint position)
{
    if (m_widgetData.position() == position)
        return;

    m_widgetData.setPosition(position);
    emit positionChanged(m_widgetData.position());
}

}

#include "moc_screenplaywidget.cpp"
