// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "widgetintegration.h"

#include <QWindow>

namespace ScreenPlay::WidgetIntegration {

Qt::WindowFlags windowFlags()
{
    // Qt::Tool maps to _NET_WM_WINDOW_TYPE_UTILITY on X11 and to a plain
    // undecorated xdg-toplevel on Wayland, which keeps the widget out of the
    // taskbar and the window switcher on both.
    return Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint | Qt::Tool;
}

void applyNativeSetup(QWindow* window)
{
    Q_UNUSED(window)
    // Keeping a window above others is compositor policy on Linux and there is
    // no portable way to ask for it, so the Qt flags above are all we set.
}

void setBackdropEnabled(QWindow* window, const bool enabled, const qreal cornerRadius)
{
    Q_UNUSED(window)
    Q_UNUSED(enabled)
    Q_UNUSED(cornerRadius)
    // No portable blur-behind. KWin exposes _KDE_NET_WM_BLUR_BEHIND_REGION on
    // X11 only, which is not worth a per-desktop code path here.
}
}
