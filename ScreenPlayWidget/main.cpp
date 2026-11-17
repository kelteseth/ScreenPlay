// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "CMakeVariables.h"
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QString>
#include <QStringList>
#include <QtWebEngineQuick>

#include "ScreenPlayCore/contenttypes.h"
#include "ScreenPlayCore/exitcodes.h"
#include "ScreenPlayCore/logginghandler.h"
#include "ScreenPlayCore/shaderurlinterceptor.h"
#include "src/widgetwindow.h"
#include <tester/TesterServer.h>

#if defined(Q_OS_WIN)
#include <sentry.h>
#endif
#if defined(Q_OS_MACOS)
#include "ScreenPlayCore/macutils.h"
#endif

int main(int argc, char* argv[])
{

    using namespace ScreenPlay;

    // Started without arguments, e.g. from the IDE, it shows the widget at
    // index below on its own.
    const bool noArguments = argc == 1;
    const QList<QPair<QString, ContentTypes::InstalledType>> contentFolder = {
        { "/widget_weather", ContentTypes::InstalledType::QMLWidget }, // 0
        { "/widget_system_stats", ContentTypes::InstalledType::QMLWidget }, // 1 (Note: CPU load Windows only)
        { "/widget_hello_world", ContentTypes::InstalledType::QMLWidget }, // 2
        { "/widget_year_countdown", ContentTypes::InstalledType::QMLWidget }, // 3
        { "/widget_analog_clock", ContentTypes::InstalledType::QMLWidget }, // 4
        { "/widget_digital_clock", ContentTypes::InstalledType::QMLWidget }, // 5
        { "/widget_rss_hackernews", ContentTypes::InstalledType::QMLWidget }, // 6
        { "/widget_rss_guardian", ContentTypes::InstalledType::QMLWidget }, // 7
        { "/widget_xkcd", ContentTypes::InstalledType::QMLWidget }, // 8
        { "/widget_audio_bars", ContentTypes::InstalledType::QMLWidget }, // 9
        { "/widget_audio_shader", ContentTypes::InstalledType::QMLWidget }, // 10
        { "/widget_cpu_cores", ContentTypes::InstalledType::QMLWidget }, // 11 (Note: per-core Windows only)
        { "/widget_network_speed", ContentTypes::InstalledType::QMLWidget }, // 12
        { "/widget_battery", ContentTypes::InstalledType::QMLWidget }, // 13
        { "/widget_disk_usage", ContentTypes::InstalledType::QMLWidget }, // 14
        { "/widget_calendar", ContentTypes::InstalledType::QMLWidget }, // 15
        { "/widget_sun_moon", ContentTypes::InstalledType::QMLWidget }, // 16
        { "/widget_now_playing", ContentTypes::InstalledType::QMLWidget }, // 17
        { "/widget_wifi", ContentTypes::InstalledType::QMLWidget }, // 18
        { "/widget_twitch_live", ContentTypes::InstalledType::QMLWidget }, // 19
        { "/widget_twitch_alert", ContentTypes::InstalledType::QMLWidget }, // 20
        { "/widget_home_assistant", ContentTypes::InstalledType::QMLWidget }, // 21
        { "/widget_gpu_usage", ContentTypes::InstalledType::QMLWidget }, // 22
        { "/widget_bambulab", ContentTypes::InstalledType::QMLWidget }, // 23
        { "/widget_fritzbox_network", ContentTypes::InstalledType::QMLWidget }, // 24
        { "/widget_fritzbox_calls", ContentTypes::InstalledType::QMLWidget }, // 25
        { "/widget_fritzbox_phone", ContentTypes::InstalledType::QMLWidget }, // 26
    };
    const int index = 17;

    // Lets keep using it until: https://bugreports.qt.io/browse/QTBUG-109401
    // QtWebEngineQuick::initialize() must run before QGuiApplication exists,
    // so the type comes from the raw arguments. QML widgets never set up
    // Chromium.
    QStringList rawArguments;
    for (int i = 0; i < argc; ++i)
        rawArguments.append(QString::fromLocal8Bit(argv[i]));
    const bool htmlWidget = noArguments
        ? contentFolder.at(index).second == ContentTypes::InstalledType::HTMLWidget
        : rawArguments.contains(QVariant::fromValue(ContentTypes::InstalledType::HTMLWidget).toString());
    if (htmlWidget)
        QtWebEngineQuick::initialize();

    QGuiApplication app(argc, argv);

    std::unique_ptr<const ScreenPlayCore::LoggingHandler> logging;

    QStringList argumentList;

    if (noArguments) {
        QString exampleContentPath = QString(SCREENPLAY_SOURCE_DIR) + "/Content";
        QString projectPath = exampleContentPath + contentFolder.at(index).first;

        // Lets center the widget
        const auto* screen = QGuiApplication::screens().at(0);
        const int offset = -200;
        const QPoint center((screen->size().width() / 2) + offset, (screen->size().height() / 2) + offset);
        const QString type = QVariant::fromValue<ContentTypes::InstalledType>(contentFolder.at(index).second).toString();

        argumentList.append(
            QStringList {
                // Docs: Don't forget that arguments must start with the name of the executable (ignored, though).
                QGuiApplication::applicationName(),
                "--projectpath", projectPath,
                "--appID", "qmz9lq4wglox5DdYaXumVgRSDeZYAUjC",
                "--type", type,
                "--posX", QString::number(center.x()),
                "--posY", QString::number(center.y()),
                "--standalone",
                "--anonymoustelemetry", "true",
                "--cornerradius", "8",
                "--theme", "Dark" });
    } else {
        argumentList = app.arguments();
    }

    QCommandLineParser parser;
    parser.setApplicationDescription("ScreenPlay Widget");
    parser.addHelpOption();
    QCommandLineOption pathOption("projectpath", "Project path", "projectpath");
    QCommandLineOption appIDOption("appID", "Application ID", "appid");
    QCommandLineOption typeOption("type", "Content type", "type");
    QCommandLineOption posXOption("posX", "X position", "positionX");
    QCommandLineOption posYOption("posY", "Y position", "positionY");
    QCommandLineOption mainAppPidOption("mainapppid", "pid of the main ScreenPlay app. User to check if we are still alive.", "mainapppid");
    QCommandLineOption anonymousTelemetryOption("anonymoustelemetry", "Enable anonymous telemetry.", "anonymoustelemetry");
    QCommandLineOption themeOption("theme", "Widget theme: Dark, Light or System.", "theme");
    QCommandLineOption testerPortOption("tester-port", "Enable the chuck_tester automation server on the given TCP port.", "port");
    QCommandLineOption cornerRadiusOption("cornerradius", "Corner radius in logical pixels.", "cornerradius");
    QCommandLineOption standaloneOption("standalone", "Run without the ScreenPlay app: no IPC connection, no --mainapppid needed.");
    QCommandLineOption settingsOption("settings", R"(Widget settings as a JSON object, like {"entities": ["light.desk"]}. Applied as if ScreenPlay sent them.)", "json");

    // Add the options to the parser
    parser.addOption(pathOption);
    parser.addOption(appIDOption);
    parser.addOption(typeOption);
    parser.addOption(posXOption);
    parser.addOption(posYOption);
    parser.addOption(mainAppPidOption);
    parser.addOption(anonymousTelemetryOption);
    parser.addOption(cornerRadiusOption);
    parser.addOption(testerPortOption);
    parser.addOption(themeOption);
    parser.addOption(standaloneOption);
    parser.addOption(settingsOption);

    // Process the actual command line arguments given by the user
    parser.process(argumentList);

    const bool standalone = parser.isSet(standaloneOption);

    // Check if all required options are provided
    if (!parser.isSet(pathOption)
        || !parser.isSet(appIDOption)
        || !parser.isSet(typeOption)
        || !parser.isSet(posXOption)
        || !parser.isSet(posYOption)
        || (!standalone && !parser.isSet(mainAppPidOption))) {
        qCritical() << "Missing required arguments. Please provide all arguments."
                    << argumentList
                    << "pathOption" << parser.value(pathOption)
                    << "appIDOption" << parser.value(appIDOption)
                    << "typeOption" << parser.value(typeOption)
                    << "posXOption" << parser.value(posXOption)
                    << "posYOption" << parser.value(posYOption)
                    << "mainAppPidOption" << parser.value(mainAppPidOption);
        return static_cast<int>(WidgetExit::Code::Invalid_ArgumentSize);
    }

    QString pid = parser.value(mainAppPidOption);
    QString appID = parser.value(appIDOption);
    // Before the window starts ScreenPlaySDK, whose message handler passes
    // every message on to this one.
    logging = std::make_unique<const ScreenPlayCore::LoggingHandler>("ScreenPlayWidget_" + appID);
    QString projectPath = parser.value(pathOption);
    QString type = parser.value(typeOption);
    QString anonymousTelemetry = parser.value(anonymousTelemetryOption); // Optional parameter

    bool okPosX = false, okPosY = false;
    const int positionX = parser.value(posXOption).toInt(&okPosX);
    if (!okPosX) {
        qWarning() << "Could not parse PositionX value to int: " << parser.value(posXOption);
        return static_cast<int>(WidgetExit::Code::Invalid_POSX);
    }

    const int positionY = parser.value(posYOption).toInt(&okPosY);
    if (!okPosY) {
        qWarning() << "Could not parse PositionY value to int: " << parser.value(posYOption);
        return static_cast<int>(WidgetExit::Code::Invalid_POSY);
    }

    bool okPid = standalone && pid.isEmpty();
    const qint64 mainAppPidInt = okPid ? 0 : pid.toInt(&okPid);
    if (!okPid) {
        qCritical("Could not parse mainAppPid");
        return static_cast<int>(WidgetExit::Code::Invalid_PID);
    }

    // Initialize Sentry for crash reporting if anonymousTelemetry is enabled
    bool enableTelemetry = false;
    if (!anonymousTelemetry.isEmpty()) {
        enableTelemetry = (anonymousTelemetry.toLower() == "true");
    }

    if (enableTelemetry) {
#if defined(Q_OS_WIN)
        sentry_options_t* options = sentry_options_new();
        sentry_options_set_dsn(options, "https://a1674017ae7dbb1ec71f64b023b36818@o428218.ingest.us.sentry.io/4510085140054016");
        QString environment = QGuiApplication::applicationVersion() + "";
        sentry_options_set_environment(options, QString(environment).toStdString().c_str());

        const QString appPath = QGuiApplication::applicationDirPath();
        sentry_options_set_handler_path(options, QString(appPath + "/crashpad_handler.exe").toStdString().c_str());
        sentry_options_set_database_path(options, appPath.toStdString().c_str());
        const int sentryInitStatus = sentry_init(options);
        if (sentryInitStatus != 0) {
            qWarning() << "Unable to init sentry crashhandler with statuscode: " << sentryInitStatus;
        }
#endif
    }

    // Declared before the view so it outlives the engine that points to it.
    ShaderUrlInterceptor shaderUrlInterceptor;
    auto quickView = std::make_shared<QQuickView>();
    quickView->engine()->addUrlInterceptor(&shaderUrlInterceptor);
    WidgetWindow spwmw(
        projectPath,
        appID,
        type,
        QPoint { positionX, positionY },
        mainAppPidInt,
        quickView,
        standalone);
    if (parser.isSet(cornerRadiusOption))
        spwmw.setCornerRadius(parser.value(cornerRadiusOption).toDouble());
    if (parser.isSet(themeOption))
        spwmw.setTheme(parser.value(themeOption));
    qmlRegisterSingletonInstance<WidgetWindow>("ScreenPlayWidget", 1, 0, "Widget", &spwmw);
    spwmw.start();

    if (parser.isSet(settingsOption)) {
        const QJsonDocument settings = QJsonDocument::fromJson(parser.value(settingsOption).toUtf8());
        if (!settings.isObject()) {
            qCritical() << "--settings is not a JSON object:" << parser.value(settingsOption);
            return static_cast<int>(WidgetExit::Code::Invalid_ArgumentSize);
        }
        // The same text ScreenPlaySDK hands over for a value from ScreenPlay.
        const QJsonObject values = settings.object();
        for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
            const QString value = it.value().isArray()
                ? QString::fromUtf8(QJsonDocument(it.value().toArray()).toJson(QJsonDocument::Compact))
                : it.value().toVariant().toString();
            spwmw.messageReceived(it.key(), value);
        }
    }

    // The manager only passes --tester-port while it runs under chuck itself,
    // so UI tests can drive the widget's own window (edit chrome, content).
    std::unique_ptr<tester::TesterServer> testerServer;
    if (parser.isSet(testerPortOption)) {
        const int port = parser.value(testerPortOption).toInt();
        if (port > 0 && port < 65536) {
            testerServer = std::make_unique<tester::TesterServer>(
                *quickView, tester::TesterServer::Config { .port = static_cast<quint16>(port), .engine = quickView->engine() });
            if (!testerServer->start()) {
                qWarning() << "tester: failed to start on port" << port;
                testerServer.reset();
            }
        } else {
            qWarning() << "Ignoring invalid --tester-port value:" << parser.value(testerPortOption);
        }
    }

#if defined(Q_OS_MACOS)
    MacUtils::showDockIcon(false);
#endif
    const int status = app.exec();
#if defined(Q_OS_WIN)
    if (enableTelemetry) {
        sentry_close();
    }
#endif
    logging.reset();
    return status;
}
