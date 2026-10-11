// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "macwindow.h"
#include "ScreenPlayCore/macutils.h"
#include "macintegration.h"

#include <QGuiApplication>

namespace ScreenPlay {
WallpaperExit::Code MacWindow::start()
{

    MacUtils::showDockIcon(false);
    auto* screen = QGuiApplication::screens().at(activeScreensList().at(0));
    m_quickView->setGeometry(screen->geometry());
    qRegisterMetaType<MacWindow*>();

    // The QML transition sizes the desktop-background cover from these; without
    // them the cover image is decoded at its native size and mis-positioned.
    setWidth(screen->geometry().width());
    setHeight(screen->geometry().height());

    // Enable the animated desktop-background crossfade for single-screen
    // wallpapers (same rule as Windows). Multi-monitor spans keep the hard cut.
    if (activeScreensList().size() == 1)
        setCanFade(true);

    // OSX Development workaround:
    // This folder needs then to be copied into the .app/Contents/MacOS/
    // for the deploy version.
    m_quickView->engine()->addImportPath(QGuiApplication::instance()->applicationDirPath() + "/qml");

    // WARNING: Setting Window flags must be called *here*!
    Qt::WindowFlags flags = m_quickView->flags();
    m_quickView->setFlags(flags | Qt::FramelessWindowHint | Qt::Desktop);
    m_quickView->setResizeMode(QQuickView::ResizeMode::SizeRootObjectToView);

    // MacIntegration::enableSpaceChangeReapply(m_reapplySpacesEnabled);
    // Qt exposes the native NSView*/NSWindow* handle via winId(), so passing it through as void* is safe here.
    void* cocoaObject = reinterpret_cast<void*>(m_quickView->winId());
    MacIntegration::setBackgroundLevel(cocoaObject);

    return WallpaperExit::Code::Ok;
}

void MacWindow::setVisible(bool show)
{
    m_quickView->setVisible(show);
}

void MacWindow::destroyThis()
{
    // Ask the QML to play the close fade-out first; it calls terminate() below
    // once the animation finishes, which is what actually quits the process (so
    // the manager's close handshake only completes after the transition). Same
    // contract as WinWindow::destroyThis().
    emit qmlExit();
}

void MacWindow::terminate()
{
    QCoreApplication::quit();
}

void MacWindow::clearComponentCache()
{
    m_quickView->engine()->clearComponentCache();
}

void MacWindow::setReapplySpacesEnabled(bool enabled)
{
    m_reapplySpacesEnabled = enabled;
    MacIntegration::enableSpaceChangeReapply(m_reapplySpacesEnabled);
}
}
#include "moc_macwindow.cpp"
