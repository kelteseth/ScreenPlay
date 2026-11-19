// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "winwindow.h"
#include "windowsintegration.h"
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QSGRendererInterface>
#include <QtQml>
#include <shellscalingapi.h>
#include <utility>
#include <vector>

#include <qt_windows.h>

Q_LOGGING_CATEGORY(wallpaperWin, "screenplay.wallpaper.win")

/*!
    \class WinWindow
    \inmodule ScreenPlayWallpaper
    \brief  ScreenPlayWindow used for the Windows implementation.
*/

namespace ScreenPlay {

WallpaperExit::Code WinWindow::start()
{
    m_windowsIntegration.setLogHandler([](const std::string& message) {
        qCInfo(wallpaperWin).noquote() << QString::fromStdString(message);
    });
    qCInfo(wallpaperWin) << "Starting on" << QSysInfo::prettyProductName() << QSysInfo::kernelVersion()
                         << "type:" << m_type << "screens:" << activeScreensList();
    const auto allScreens = QGuiApplication::screens();
    for (const auto& screen : allScreens) {
        qCInfo(wallpaperWin) << "Screen" << screen->name() << screen->geometry()
                             << "scale:" << screen->devicePixelRatio() << "refresh rate:" << screen->refreshRate();
    }
    connect(m_quickView.get(), &QQuickWindow::frameSwapped, this, [this]() { ++m_framesSwapped; });
    // A wallpaper can start without an error and still show nothing, which
    // only the frame count and the window tree a few seconds in can tell.
    QTimer::singleShot(5000, this, [this]() { logDiagnostics("5 seconds after start"); });

    connect(
        m_quickView.get(), &QQuickView::statusChanged, this, [this](auto status) {
            if (status == QQuickView::Status::Error) {
                destroyThis();
            }
        },
        Qt::QueuedConnection);
    auto* guiAppInst = dynamic_cast<QGuiApplication*>(QGuiApplication::instance());

    connect(guiAppInst, &QGuiApplication::screenAdded, this, &WinWindow::reconfigureWindowGeometry);
    connect(guiAppInst, &QGuiApplication::screenRemoved, this, &WinWindow::reconfigureWindowGeometry);
    connect(guiAppInst, &QGuiApplication::primaryScreenChanged, this, &WinWindow::reconfigureWindowGeometry);
    connect(this, &BaseWindow::reloadQML, this, &WinWindow::clearComponentCache);
    connect(&m_checkForFullScreenWindowTimer, &QTimer::timeout, this, &WinWindow::checkForFullScreenWindow);
    guiAppInst->installNativeEventFilter(this);

    const auto screens = QGuiApplication::screens();
    for (const auto& screen : screens) {
        connect(screen, &QScreen::geometryChanged, this, &WinWindow::reconfigureWindowGeometry);
    }

    auto winHandle = reinterpret_cast<HWND>(m_quickView->winId());
    if (winHandle)
        m_windowsIntegration.setWindowHandle(winHandle);

    if (!IsWindow(m_windowsIntegration.windowHandle())) {
        qCCritical(wallpaperWin, "Could not get a valid window handle!");
        return WallpaperExit::Code::Invalid_Start_Windows_HandleError;
    }
    qRegisterMetaType<WinWindow*>();

    m_quickView->setResizeMode(QQuickView::ResizeMode::SizeRootObjectToView);
    if (configureWindowGeometry() != Placement::Ok) {
        m_windowsIntegration.logWindowState("start failed");
        return WallpaperExit::Code::Invalid_Start_Configure_Window_Geometry_Error;
    }

    // We do not support autopause for multi monitor wallpaper and
    // wallpaper than contain audio, see BaseWindow::setup().
    if (activeScreensList().length() == 1) {
        if (m_currentState->checkWallpaperVisible()) {
            m_checkForFullScreenWindowTimer.start(10);
        }
    }

    m_quickView->show();
    return WallpaperExit::Code::Ok;
    // Still a bit buggy and we only need it for these types of
    // wallpaper anyway...
    if (m_type == ScreenPlay::ContentTypes::InstalledType::QMLWallpaper
        || m_type == ScreenPlay::ContentTypes::InstalledType::HTMLWallpaper
        || m_type == ScreenPlay::ContentTypes::InstalledType::WebsiteWallpaper) {

        QTimer::singleShot(1000, this, [&]() {
            m_windowsIntegration.setupWindowMouseHook();
            // Set up the mouse event handler
            m_windowsIntegration.setMouseEventHandler([this](DWORD mouseButton, UINT type, POINT p) {
                Qt::MouseButton button = Qt::NoButton;
                QEvent::Type eventType = QEvent::None;

                // Determine the Qt mouse event type and button
                switch (type) {
                case WM_LBUTTONDOWN:
                    eventType = QEvent::MouseButtonPress;
                    button = Qt::LeftButton;
                    break;
                case WM_LBUTTONUP:
                    eventType = QEvent::MouseButtonRelease;
                    button = Qt::LeftButton;
                    break;
                case WM_RBUTTONDOWN:
                    eventType = QEvent::MouseButtonPress;
                    button = Qt::RightButton;
                    break;
                case WM_RBUTTONUP:
                    eventType = QEvent::MouseButtonRelease;
                    button = Qt::RightButton;
                    break;
                case WM_MOUSEMOVE:
                    eventType = QEvent::MouseMove;
                    button = Qt::NoButton;
                    break;
                    // Add more cases as needed
                }

                // Convert POINT to global position
                QPoint globalPos(p.x, p.y);

                // Convert global position to local position within the target widget
                QPoint localPos = m_quickView->mapFromGlobal(globalPos);

                // Create the QMouseEvent
                QMouseEvent* qEvent = new QMouseEvent(eventType, localPos, globalPos, button, button, QGuiApplication::keyboardModifiers());

                // Handle the mouse event
                // For example, logging the mouse button and position
                // qDebug() << "Mouse event: Button=" << mouseButton << ", Type=" << type
                //         << ", Position=(" << p.x << ", " << p.y << ")" << globalPos << localPos << button;
                // Post the event to the target widget
                QCoreApplication::postEvent(m_quickView.get(), qEvent);
            });

            // Inside your main application or somewhere appropriate
            m_windowsIntegration.setupWindowKeyboardHook();
            // Set up the keyboard event handler
            m_windowsIntegration.setKeyboardEventHandler([this](UINT vkCode, bool keyDown) {
                QEvent::Type eventType = keyDown ? QEvent::KeyPress : QEvent::KeyRelease;

                // Map the vkCode to Qt key code if necessary
                auto [qtKey, text] = mapVirtualKeyToQtKey(vkCode); // Implement this function based on your needs

                // Create the QKeyEvent
                QKeyEvent* qEvent = new QKeyEvent(eventType, qtKey, Qt::NoModifier, text);

                // Handle the keyboard event
                // For example, logging the key press
                // qDebug() << "Keyboard event: Key=" << vkCode << ", Type=" << (keyDown ? "KeyDown" : "KeyUp") << qEvent;

                // Post the event to the target widget
                QCoreApplication::postEvent(m_quickView.get(), qEvent);
            });
        });
    }
    return WallpaperExit::Code::Ok;
}

/*!
  \brief Calls ShowWindow function to set the main window in/visible.
*/
void WinWindow::setVisible(bool show)
{
    // ShowWindow returns whether the window was visible before, not whether
    // the call worked.
    const bool wasVisible = ShowWindow(m_windowsIntegration.windowHandle(), show ? SW_SHOW : SW_HIDE);
    qCInfo(wallpaperWin) << (show ? "Show window," : "Hide window,") << "was visible before:" << wasVisible
                         << "is visible now:" << (IsWindowVisible(m_windowsIntegration.windowHandle()) != 0);
}

static QString graphicsApiName(QSGRendererInterface::GraphicsApi api)
{
    switch (api) {
    case QSGRendererInterface::Software:
        return "Software";
    case QSGRendererInterface::OpenGL:
        return "OpenGL";
    case QSGRendererInterface::Direct3D11:
        return "Direct3D11";
    case QSGRendererInterface::Direct3D12:
        return "Direct3D12";
    case QSGRendererInterface::Vulkan:
        return "Vulkan";
    default:
        return QString("Other (%1)").arg(static_cast<int>(api));
    }
}

/*!
  \brief Logs what is needed to tell why a running wallpaper shows nothing:
         whether frames are rendered and with which graphics API, and where
         the window sits in the desktop of Explorer.
*/
void WinWindow::logDiagnostics(const QString& reason)
{
    const auto* renderer = m_quickView->rendererInterface();
    qCInfo(wallpaperWin).noquote() << "Diagnostics" << reason
                                   << "| graphics api:" << (renderer ? graphicsApiName(renderer->graphicsApi()) : "none")
                                   << "| frames rendered:" << m_framesSwapped
                                   << "| exposed:" << m_quickView->isExposed()
                                   << "| visible:" << m_quickView->isVisible()
                                   << "| scene graph ready:" << m_quickView->isSceneGraphInitialized()
                                   << "| paused by fullscreen check:" << m_currentState->visualsPaused();
    qCInfo(wallpaperWin) << "View geometry:" << m_quickView->geometry() << "status:" << m_quickView->status()
                         << "source:" << projectSourceFileAbsolute();
    m_windowsIntegration.logWindowState(reason.toStdString());
}

/*!
  \brief This function fires a qmlExit() signal to the UI for it to handle
         nice fade out animation first. Then the UI is responsible for calling
         WinWindow::terminate().
*/
void WinWindow::destroyThis()
{
    emit qmlExit();
}

WinWindow::Placement WinWindow::setupWallpaperForOneScreen(int activeScreen)
{
    auto updateWindowSize = [this](const int width, const int height) {
        setWidth(width);
        setHeight(height);
        m_quickView->setWidth(width);
        m_quickView->setHeight(height);
    };
    WindowsIntegration::MonitorResult monitor = m_windowsIntegration.setupWallpaperForOneScreen(activeScreen, updateWindowSize);
    if (monitor.status == WindowsIntegration::MonitorResultStatus::MonitorIterationError) {
        qCWarning(wallpaperWin) << "Monitor" << activeScreen << "is not connected";
        return Placement::MonitorMissing;
    }
    if (monitor.status != WindowsIntegration::MonitorResultStatus::Ok) {
        qCCritical(wallpaperWin) << "setupWallpaperForOneScreen failed status:" << std::to_underlying(monitor.status);
        return Placement::Failed;
    }
    return Placement::Ok;
}

/*!
  \brief This method is called if the user want to have one wallpaper on all windows.
*/
bool WinWindow::setupWallpaperForAllScreens()
{
    WindowsIntegration::SpanResult span = m_windowsIntegration.setupWallpaperForAllScreens();
    if (!span.success) {
        qCCritical(wallpaperWin) << "setupWallpaperForAllScreens failed";
        return false;
    }
    setWidth(span.width);
    setHeight(span.height);
    m_quickView->setWidth(width());
    m_quickView->setHeight(height());
    return true;
}

/*!
  \brief This method is called if the user want to have one wallpaper on multiple windows.
*/
bool WinWindow::setupWallpaperForMultipleScreens(const QVector<int>& activeScreensList)
{
    std::vector<int> activeScreens(activeScreensList.begin(), activeScreensList.end());
    WindowsIntegration::SpanResult span = m_windowsIntegration.setupWallpaperForMultipleScreens(activeScreens);
    if (!span.success) {
        qCCritical(wallpaperWin) << "setupWallpaperForMultipleScreens failed";
        return false;
    }
    setWidth(span.width);
    setHeight(span.height);
    m_quickView->setWidth(width());
    m_quickView->setHeight(height());
    return true;
}

/*!
   \brief Sets the size and the parent to the worker handle to be displayed behind the
          desktop icons. On \c Placement::Failed the wallpaper shows nothing,
          so the caller has to close the process for the main app to notice
          and restart it.
*/
WinWindow::Placement WinWindow::configureWindowGeometry()
{
    if (!m_windowsIntegration.searchWorkerWindowToParentTo()) {
        qCCritical(wallpaperWin) << "No worker window found";
        return Placement::Failed;
    }
    if (!IsWindow(m_windowsIntegration.windowHandleWorker())) {
        qCCritical(wallpaperWin) << "Could not get a valid worker window handle";
        return Placement::Failed;
    }

    // WARNING: Setting Window flags must be called *here*!
    SetWindowLongPtr(m_windowsIntegration.windowHandle(), GWL_EXSTYLE, WS_EX_LEFT | WS_EX_LTRREADING | WS_EX_RIGHTSCROLLBAR | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT);
    SetWindowLongPtr(m_windowsIntegration.windowHandle(), GWL_STYLE, WS_POPUP);

    // Ether for one Screen or for all
    if ((QGuiApplication::screens().length() == activeScreensList().length()) && (activeScreensList().length() != 1)) {
        return setupWallpaperForAllScreens() ? Placement::Ok : Placement::Failed;
    } else if (activeScreensList().length() == 1) {
        const Placement placement = setupWallpaperForOneScreen(activeScreensList().at(0));
        if (placement == Placement::Ok)
            setCanFade(true);
        return placement;
    } else if (activeScreensList().length() > 1) {
        return setupWallpaperForMultipleScreens(activeScreensList()) ? Placement::Ok : Placement::Failed;
    }
    qCCritical(wallpaperWin) << "No screen to show the wallpaper on";
    return Placement::Failed;
}

/*!
  \brief Places the window again after the monitor setup changed. Closes the
         process when that fails, so the main app restarts the wallpaper
         instead of showing it as running while nothing is on screen. A
         missing monitor is not a failure: the process keeps running and
         places the window again when the monitor is back.
*/
void WinWindow::reconfigureWindowGeometry()
{
    if (m_terminating || configureWindowGeometry() != Placement::Failed)
        return;
    qCCritical(wallpaperWin) << "Could not place the window after a monitor change, closing";
    m_windowsIntegration.logWindowState("monitor change failed");
    QGuiApplication::exit(std::to_underlying(WallpaperExit::Code::Invalid_Start_Configure_Window_Geometry_Error));
}

/*!
  \brief Notices when Explorer destroys our window. Our window is a child of
         Explorer's WorkerW, and Windows destroys child windows with their
         parent, even across processes. Explorer can destroy our window on
         resume from standby and on restart, which would otherwise leave this
         process running with nothing on screen.
*/
bool WinWindow::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    Q_UNUSED(result)
    if (m_terminating || eventType != "windows_generic_MSG")
        return false;

    const auto* msg = static_cast<const MSG*>(message);
    if (msg->message == WM_DESTROY && msg->hwnd == m_windowsIntegration.windowHandle()) {
        // Qt's own teardown sends WM_DESTROY too, but then it drops or replaces
        // its platform window. Only an external destroy leaves Qt holding a
        // dead HWND. Checking the WorkerW instead is not enough: on resume from
        // standby Explorer can destroy our window and keep the WorkerW.
        QTimer::singleShot(1000, this, [this]() {
            if (!m_quickView->handle() || IsWindow(reinterpret_cast<HWND>(m_quickView->winId())))
                return;
            qCWarning(wallpaperWin) << "Window destroyed by Explorer, recreating it";
            recreateWindow(1);
        });
    }
    return false;
}

void WinWindow::recreateWindow(int attempt)
{
    if (m_terminating)
        return;

    // Explorer can take several seconds to bring the WorkerW back after a
    // restart or a slow resume from standby.
    if (!m_windowsIntegration.searchWorkerWindowToParentTo()) {
        constexpr int maxAttempts = 30;
        if (attempt >= maxAttempts) {
            qCCritical(wallpaperWin) << "No worker window found after" << attempt << "attempts";
            m_windowsIntegration.logWindowState("recreating the window failed");
            QGuiApplication::exit(std::to_underlying(WallpaperExit::Code::Invalid_Start_Configure_Window_Geometry_Error));
            return;
        }
        QTimer::singleShot(1000, this, [this, attempt]() { recreateWindow(attempt + 1); });
        return;
    }

    // Qt still holds the dead HWND. destroy() drops it together with the
    // swapchain, so the next winId() creates a fresh native window.
    m_quickView->destroy();
    const auto winHandle = reinterpret_cast<HWND>(m_quickView->winId());
    if (!IsWindow(winHandle)) {
        qCCritical(wallpaperWin) << "Could not recreate the window handle";
        QGuiApplication::exit(std::to_underlying(WallpaperExit::Code::Invalid_Start_Windows_HandleError));
        return;
    }
    m_windowsIntegration.setWindowHandle(winHandle);
    if (configureWindowGeometry() != Placement::Ok) {
        qCCritical(wallpaperWin) << "Could not place the recreated window, closing";
        m_windowsIntegration.logWindowState("recreating the window failed");
        QGuiApplication::exit(std::to_underlying(WallpaperExit::Code::Invalid_Start_Configure_Window_Geometry_Error));
        return;
    }
    m_quickView->show();
    QTimer::singleShot(5000, this, [this]() { logDiagnostics("5 seconds after recreating the window"); });
}

std::tuple<int, QString> WinWindow::mapVirtualKeyToQtKey(UINT vkCode)
{
    switch (vkCode) {
    case VK_BACK:
        return { Qt::Key_Backspace, QString() };
    case VK_TAB:
        return { Qt::Key_Tab, QString("\t") };
    case VK_CLEAR:
        return { Qt::Key_Clear, QString() };
    case VK_RETURN:
        return { Qt::Key_Return, QString("\r") };
    // ... rest of the cases ...
    case VK_SPACE:
        return { Qt::Key_Space, QString(" ") };
    // Extra keys
    case 0x21: // '!'
        return { Qt::Key_Exclam, QString("!") };
    case 0x40: // '@'
        return { Qt::Key_At, QString("@") };
    case 0x23: // '#'
        return { Qt::Key_NumberSign, QString("#") };
    case 0x24: // '$'
        return { Qt::Key_Dollar, QString("$") };
    case 0x25: // '%'
        return { Qt::Key_Percent, QString("%") };
    case 0x5E: // '^'
        return { Qt::Key_AsciiCircum, QString("^") };
    case 0x26: // '&'
        return { Qt::Key_Ampersand, QString("&") };
    case 0x2A: // '*'
        return { Qt::Key_Asterisk, QString("*") };
    case 0x28: // '('
        return { Qt::Key_ParenLeft, QString("(") };
    case 0x29: // ')'
        return { Qt::Key_ParenRight, QString(")") };
    case 0x5F: // '_'
        return { Qt::Key_Underscore, QString("_") };
    case 0x2B: // '+'
        return { Qt::Key_Plus, QString("+") };
    case 0x2D: // '-'
        return { Qt::Key_Minus, QString("-") };
    case 0x3D: // '='
        return { Qt::Key_Equal, QString("=") };
    case 0x5B: // '['
        return { Qt::Key_BracketLeft, QString("[") };
    case 0x5D: // ']'
        return { Qt::Key_BracketRight, QString("]") };
    case 0x7B: // '{'
        return { Qt::Key_BraceLeft, QString("{") };
    case 0x7D: // '}'
        return { Qt::Key_BraceRight, QString("}") };
    case 0x3B: // ';'
        return { Qt::Key_Semicolon, QString(";") };
    case 0x27: // '''
        return { Qt::Key_Apostrophe, QString("'") };
    case 0x3A: // ':'
        return { Qt::Key_Colon, QString(":") };
    case 0x22: // '"'
        return { Qt::Key_QuoteDbl, QString("\"") };
    case 0x2F: // '/'
        return { Qt::Key_Slash, QString("/") };
    case 0x2E: // '.'
        return { Qt::Key_Period, QString(".") };
    case 0x3E: // '>'
        return { Qt::Key_Greater, QString(">") };
    case 0x2C: // ','
        return { Qt::Key_Comma, QString(",") };
    case 0x3F: // '?'
        return { Qt::Key_Question, QString("?") };
    // Numeric keys
    case 0x30:
        return { Qt::Key_0, QString("0") };
    case 0x31:
        return { Qt::Key_1, QString("1") };
    case 0x32:
        return { Qt::Key_2, QString("2") };
    case 0x33:
        return { Qt::Key_3, QString("3") };
    case 0x34:
        return { Qt::Key_4, QString("4") };
    case 0x35:
        return { Qt::Key_5, QString("5") };
    case 0x36:
        return { Qt::Key_6, QString("6") };
    case 0x37:
        return { Qt::Key_7, QString("7") };
    case 0x38:
        return { Qt::Key_8, QString("8") };
    case 0x39:
        return { Qt::Key_9, QString("9") };

        // Alphabet keys
    case 0x41:
        return { Qt::Key_A, QString("a") };
    case 0x42:
        return { Qt::Key_B, QString("b") };
    case 0x43:
        return { Qt::Key_C, QString("c") };
    case 0x44:
        return { Qt::Key_D, QString("d") };
    case 0x45:
        return { Qt::Key_E, QString("e") };
    case 0x46:
        return { Qt::Key_F, QString("f") };
    case 0x47:
        return { Qt::Key_G, QString("g") };
    case 0x48:
        return { Qt::Key_H, QString("h") };
    case 0x49:
        return { Qt::Key_I, QString("i") };
    case 0x4A:
        return { Qt::Key_J, QString("j") };
    case 0x4B:
        return { Qt::Key_K, QString("k") };
    case 0x4C:
        return { Qt::Key_L, QString("l") };
    case 0x4D:
        return { Qt::Key_M, QString("m") };
    case 0x4E:
        return { Qt::Key_N, QString("n") };
    case 0x4F:
        return { Qt::Key_O, QString("o") };
    case 0x50:
        return { Qt::Key_P, QString("p") };
    case 0x51:
        return { Qt::Key_Q, QString("q") };
    case 0x52:
        return { Qt::Key_R, QString("r") };
    case 0x53:
        return { Qt::Key_S, QString("s") };
    case 0x54:
        return { Qt::Key_T, QString("t") };
    case 0x55:
        return { Qt::Key_U, QString("u") };
    case 0x56:
        return { Qt::Key_V, QString("v") };
    case 0x57:
        return { Qt::Key_W, QString("w") };
    case 0x58:
        return { Qt::Key_X, QString("x") };
    case 0x59:
        return { Qt::Key_Y, QString("y") };
    case 0x5A:
        return { Qt::Key_Z, QString("z") };
    default:
        return { Qt::Key_unknown, QString() };
    }
}

/*!
  \brief Custom exit method to force a redraw of the window so that
         the default desktop wallpaper can be seen agian.
*/
void WinWindow::terminate()
{
    m_terminating = true;

    ShowWindow(m_windowsIntegration.windowHandle(), SW_HIDE);

    // Force refresh so that we display the regular
    // desktop wallpaper again
    ShowWindow(m_windowsIntegration.windowHandleWorker(), SW_HIDE);
    ShowWindow(m_windowsIntegration.windowHandleWorker(), SW_SHOW);

    m_windowsIntegration.unhookKeyboard();
    m_windowsIntegration.unhookMouse();

    QGuiApplication::quit();
}

/*!
  \brief Call the qml engine clearComponentCache. This function is used for
         refreshing wallpaper when the content has changed. For example this
         is needed for live editing when the content is chached.
*/
void WinWindow::clearComponentCache()
{
    m_quickView->engine()->clearComponentCache();
}

void WinWindow::checkForFullScreenWindow()
{
    bool hasFullscreenWindow = m_windowsIntegration.checkForFullScreenWindow(m_windowsIntegration.windowHandle());

    m_currentState->setVisualsPaused(hasFullscreenWindow);
}
}

#include "moc_winwindow.cpp"
