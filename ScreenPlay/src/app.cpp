// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/app.h"
#include "CMakeVariables.h"
#include "ScreenPlay/errormanager.h"
#include "ScreenPlayCore/godothandler.h"

#if SCREENPLAY_STEAM_VERSION
#include "steamutil.h"
#endif

#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QLoggingCategory>
#include <QObject>
#include <QProcessEnvironment>
#include <QQuickStyle>
#include <QStringList>
#include <QUrl>
#include <QVersionNumber>
#include <QtGlobal>
#include <QtSvg>

Q_LOGGING_CATEGORY(app, "screenplay.app")

#if defined(Q_OS_MACOS)
#include "ScreenPlayCore/macutils.h"
#endif

namespace ScreenPlay {

/*!
    \module ScreenPlay
    \title ScreenPlay
    \brief Module for ScreenPlay.
*/
/*!
    \namespace ScreenPlay
    \inmodule ScreenPlay
    \brief Namespace for ScreenPlay.
*/

/*!
    \class ScreenPlay::App
    \inmodule ScreenPlay
    \brief The App class contains all members for ScreenPlay.
*/

/*!
    \brief Constructs the App and all owned sub-systems. Engine-dependent
    wiring (e.g. retranslation) is deferred to attachEngine() so the QML
    engine is available before any QML-side side effects run.
*/
App::App(QObject* parent)
    : QObject(parent)
{
    Util::loadBundledFonts();
#if defined(Q_OS_MACOS)
    MacUtils::showMenuItemImages();
#endif
    using std::make_shared, std::make_unique;

    m_errorManager = make_shared<ErrorManager>();
    m_uiAppStateSignals = make_unique<UiAppStateSignals>();
    m_frameStats = make_unique<FrameStats>();
    m_screenPlayManager = make_unique<ScreenPlayManager>();
    m_globalVariables = make_shared<GlobalVariables>();
    m_monitorListModel = make_shared<MonitorListModel>();
    m_util = make_unique<Util>();
    m_installedContentMigrator = make_unique<InstalledContentMigrator>();
    m_godotHandler = make_unique<GodotHandler>();
    m_profileListModel = make_shared<ProfileListModel>(m_globalVariables);
    m_settings = make_shared<Settings>(m_globalVariables);
    m_contentUsageStore = make_shared<ContentUsageStore>(m_globalVariables->localSettingsPath().toString() + "/content_usage.sqlite");
    m_installedListModel = make_shared<InstalledListModel>(m_globalVariables, m_settings, m_contentUsageStore);
    m_installedListFilter = make_shared<InstalledListFilter>(m_installedListModel, m_settings);
#if SCREENPLAY_STEAM_VERSION
    m_steamUtil = make_shared<ScreenPlayWorkshop::SteamUtil>();
    QObject::connect(m_installedListModel.get(), &InstalledListModel::steamItemRemoved, m_steamUtil.get(), &ScreenPlayWorkshop::SteamUtil::unsubscribe);
#endif

    // Only create anonymousTelemetry if user did not disallow!
    if (m_settings->anonymousTelemetry()) {
#if defined(Q_OS_WIN)

        sentry_options_t* options = sentry_options_new();
        sentry_options_set_dsn(options, "https://e9481f935713b95a81c0c0a86806afe9@o428218.ingest.us.sentry.io/4510085149818880");
        QString environment = QGuiApplication::applicationVersion() + "";
        sentry_options_set_environment(options, QString(environment).toStdString().c_str());

        sentry_options_set_handler_path(options, QString(QGuiApplication::applicationDirPath() + "/crashpad_handler" + Util().executableBinEnding()).toStdString().c_str());
        sentry_options_set_database_path(options, QGuiApplication::applicationDirPath().toStdString().c_str());
        const int sentryInitStatus = sentry_init(options);
        if (sentryInitStatus != 0) {
            qCWarning(app) << "Unable to inti sentry crashhandler with statuscode: " << sentryInitStatus;
        }
#endif
    }

    m_create = make_unique<Create>(m_globalVariables);
    QObject::connect(m_create.get(), &Create::finished, m_installedListModel.get(), &InstalledListModel::reset);

    m_wizards = make_unique<Wizards>(m_globalVariables);

    // When the installed storage path changed
    QObject::connect(m_settings.get(), &Settings::resetInstalledListmodel, m_installedListModel.get(), &InstalledListModel::reset);
    QObject::connect(m_settings.get(), &Settings::requestRetranslation, this, &App::requestRetranslation);
    m_settings->setupLanguage();

    QObject::connect(m_globalVariables.get(), &GlobalVariables::localStoragePathChanged, this, [this](QUrl localStoragePath) {
        emit m_settings->resetInstalledListmodel();
        m_settings->setqSetting("ScreenPlayContentPath", localStoragePath.toString());
    });

    auto* guiAppInst = dynamic_cast<QGuiApplication*>(QGuiApplication::instance());

    // macOS Cmd+Q, the dock icon Quit and a system logout all end up as a
    // QEvent::Quit, which by default kills the app right away and leaves every
    // wallpaper and widget process running. See eventFilter().
    guiAppInst->installEventFilter(this);

    // Set visible if the -silent parameter was not set
    if (guiAppInst->arguments().contains("-silent")) {
        qCInfo(app) << "Starting in silent mode.";
        settings()->setSilentStart(true);
    }

    // Must be called last to display an error message on startup by the qml engine
    m_screenPlayManager->init(m_globalVariables, m_monitorListModel, m_settings, m_errorManager, m_contentUsageStore);

    if (!m_settings->contentMigrationPending()) {
        m_screenPlayManager->loadProfilesOrDefaults();
        return;
    }
    // Profiles start wallpapers, which would lock the files being moved.
    QObject::connect(m_installedContentMigrator.get(), &InstalledContentMigrator::finished, this, [this]() {
        m_settings->finishContentMigration();
        m_installedListModel->init();
        m_installedListModel->reset();
        m_screenPlayManager->loadProfilesOrDefaults(); }, Qt::SingleShotConnection);
    m_installedContentMigrator->start(
        m_globalVariables->steamWorkshopPath().toLocalFile(),
        m_globalVariables->localStoragePath().toLocalFile(),
        m_globalVariables->localSettingsPath().toLocalFile() + "/profiles.json");
}

App::~App()
{
#if defined(Q_OS_WIN)
    if (settings()->anonymousTelemetry()) {
        sentry_close();
    }
#endif
}

/*!
    \brief Qt 6 declarative singleton factory. The QML engine calls this on
    first access of \c App from QML and takes ownership of the returned
    instance. Wires the engine reference and any engine-dependent signals.
*/
App* App::create(QQmlEngine* engine, QJSEngine* /*jsEngine*/)
{
    qCInfo(app) << "App singleton created via QML factory";
    auto* instance = new App;
    instance->attachEngine(engine);
    return instance;
}

void App::attachEngine(QQmlEngine* engine)
{
    m_engine = engine;

    if (m_errorManager) {
        m_errorManager->setQmlReady(true);
    } else {
        qCCritical(app) << "attachEngine without ErrorManager - queued errors can never be shown";
    }

    if (auto* appEngine = qobject_cast<QQmlApplicationEngine*>(engine)) {
        QObject::connect(
            m_settings.get(),
            &Settings::requestRetranslation,
            appEngine,
            &QQmlApplicationEngine::retranslate);
    }
}

QString App::version() const
{
    return QGuiApplication::applicationVersion();
}

/*!
    \brief Calls QGuiApplication quit() and can be used to do additional
           tasks before exiting.
*/
QCoro::QmlTask App::exit()
{
    return QCoro::QmlTask(exitTask());
}

QCoro::Task<void> App::exitTask()
{
    // Shutting down is async, so a second quit request while it runs would
    // start a second shutdown.
    if (m_isExiting)
        co_return;
    m_isExiting = true;
    // Emitted before the shutdown starts so the closing overlay covers the
    // pages that empty out while the processes are closed.
    emit isExitingChanged();

    const Result result = co_await m_screenPlayManager->shutdown();
    if (!result.success())
        qCritical() << "Shutdown reported failure, exiting anyway:" << result.message();
    emit requestExit();
}

/*!
    \brief Turns a platform quit request into our own shutdown. Ignoring the
           event cancels the platform side quit, so the wallpaper and widget
           processes get closed first and we exit via requestExit() afterwards.
*/
bool App::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == QGuiApplication::instance() && event->type() == QEvent::Quit) {
        qCInfo(app) << "Quit requested, closing all wallpaper and widgets first";
        event->ignore();
        // Fire and forget: the coroutine keeps itself alive until it finishes.
        exitTask();
        return true;
    }
    return QObject::eventFilter(watched, event);
}

void App::showDockIcon(const bool show)
{
#if defined(Q_OS_MACOS)
    MacUtils::instance()->showDockIcon(show);
#endif
}

}

#include "moc_app.cpp"
