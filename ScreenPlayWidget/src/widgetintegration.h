// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QtCore/Qt>

class QWindow;

namespace ScreenPlay::WidgetIntegration {

/*!
 * Window flags for a floating desktop widget on the current platform.
 * One implementation per OS is selected at build time, so callers never
 * need to branch on the platform themselves.
 */
Qt::WindowFlags windowFlags();

/*!
 * Native window setup that Qt flags cannot express: window level, virtual
 * desktop / Space behaviour and per-pixel translucency. Requires a created
 * native handle, so call this after the window exists. Safe to call again;
 * some compositors reset these when the window is re-shown.
 */
void applyNativeSetup(QWindow* window);

/*!
 * Enable or disable the translucent backdrop drawn behind the widget content.
 * A no-op on platforms without a system backdrop.
 */
void setBackdropEnabled(QWindow* window, const bool enabled);

/*!
 * Corner radius the QML chrome should draw with, in logical pixels. The
 * backdrop is rounded natively to the same value, so returning 0 keeps the
 * chrome square where the platform cannot round its own backdrop.
 */
qreal cornerRadius();
}
