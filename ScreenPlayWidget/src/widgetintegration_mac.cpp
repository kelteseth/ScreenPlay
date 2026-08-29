// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "widgetintegration.h"

#include <QWindow>

namespace ScreenPlay::WidgetIntegration {

// Implemented in widgetintegration_mac.mm. Qt exposes the native NSView* via
// winId(), so passing it through as void* keeps the Cocoa code Qt-free.
void applyNativeSetupImpl(void* cocoaWindowOrView);
void setBackdropEnabledImpl(void* cocoaWindowOrView, const bool enabled, const double cornerRadius);

qreal cornerRadius()
{
    return 8.0;
}

Qt::WindowFlags windowFlags()
{
    // Qt::Tool would map to an NSPanel that hides whenever the widget loses
    // focus. We stay a plain frameless window and set the level and collection
    // behaviour natively instead.
    return Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint;
}

void applyNativeSetup(QWindow* window)
{
    if (!window)
        return;
    applyNativeSetupImpl(reinterpret_cast<void*>(window->winId()));
}

void setBackdropEnabled(QWindow* window, const bool enabled)
{
    if (!window)
        return;
    setBackdropEnabledImpl(reinterpret_cast<void*>(window->winId()), enabled, cornerRadius());
}
}
