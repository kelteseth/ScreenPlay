// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "CMakeVariables.h"
#include <QDir>
#include <QDirIterator>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QString>
#include <QStringList>
#include <QtWebEngineQuick>

#include "ScreenPlayCore/contenttypes.h"
#include "ScreenPlayCore/exitcodes.h"
#include "ScreenPlayCore/logginghandler.h"
#include "src/widgetwindow.h"

#if defined(Q_OS_WIN)
#include <sentry.h>
#endif
#if defined(Q_OS_MACOS)
#include "ScreenPlayCore/macutils.h"
#endif

int main(int argc, char* argv[])
{

    using namespace ScreenPlay;
    // Lets keep using it until: https://bugreports.qt.io/browse/QTBUG-109401
    QtWebEngineQuick::initialize();

    QGuiApplication app(argc, argv);

    // Load the same bundled fonts as the main app (App::App) so widgets render
    // in Google Sans Flex (requested in qtquickcontrols2.conf) instead of the
    // system default. The fonts ship next to the executable in assets/fonts.
    {
        QString fontsPath = QGuiApplication::applicationDirPath() + "/assets/fonts/";
#if defined(Q_OS_MACOS)
        fontsPath = QGuiApplication::applicationDirPath() + "/../Resources/fonts/";
#endif
        const QDir fontsDir(fontsPath);
        if (!fontsDir.isEmpty() && fontsDir.exists()) {
            QDirIterator it(fontsPath, { "*.ttf", "*.otf" }, QDir::Files);
            while (it.hasNext()) {
                QFontDatabase::addApplicationFont(it.next());
            }
        } else {
            qWarning() << "Unable to load fonts from: " << fontsPath;
        }
    }

    std::unique_ptr<const ScreenPlayCore::LoggingHandler> logging;

    QStringList argumentList;

    // If we start with only one argument (path, appID, type),
    // it means we want to test a single widget
    if (app.arguments().length() == 1) {
        QString exampleContentPath = QString(SCREENPLAY_SOURCE_DIR) + "/Content";
        using namespace ScreenPlay;
        QList<QPair<QString, ContentTypes::InstalledType>> contentFolder = {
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
        };
        const int index = 9;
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
                "--mainapppid", "1",
                "--anonymoustelemetry", "true" });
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

    // Add the options to the parser
    parser.addOption(pathOption);
    parser.addOption(appIDOption);
    parser.addOption(typeOption);
    parser.addOption(posXOption);
    parser.addOption(posYOption);
    parser.addOption(mainAppPidOption);
    parser.addOption(anonymousTelemetryOption);

    // Process the actual command line arguments given by the user
    parser.process(argumentList);

    // Check if all required options are provided
    if (!parser.isSet(pathOption)
        || !parser.isSet(appIDOption)
        || !parser.isSet(typeOption)
        || !parser.isSet(posXOption)
        || !parser.isSet(posYOption)
        || !parser.isSet(mainAppPidOption)) {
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

    bool okPid = false;
    const qint64 mainAppPidInt = pid.toInt(&okPid);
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

    auto quickView = std::make_shared<QQuickView>();
    WidgetWindow spwmw(
        projectPath,
        appID,
        type,
        QPoint { positionX, positionY },
        mainAppPidInt,
        quickView,
        false);
    qmlRegisterSingletonInstance<WidgetWindow>("ScreenPlayWidget", 1, 0, "Widget", &spwmw);
    spwmw.start();

#if defined(Q_OS_MACOS)
    MacUtils::showDockIcon(false);
#endif
    logging = std::make_unique<const ScreenPlayCore::LoggingHandler>("ScreenPlayWidget_" + appID);
    const int status = app.exec();
#if defined(Q_OS_WIN)
    if (enableTelemetry) {
        sentry_close();
    }
#endif
    logging.reset();
    return status;
}
