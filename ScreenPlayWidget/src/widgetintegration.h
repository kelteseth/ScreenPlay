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
 * Enable or disable the translucent backdrop drawn behind the widget content,
 * rounded to \a cornerRadius logical pixels like the QML around it. Call it
 * again to change the radius of an enabled backdrop. Where the platform cannot
 * round its backdrop to that radius, the backdrop is left off rather than
 * showing square corners behind the rounded widget.
 */
void setBackdropEnabled(QWindow* window, const bool enabled, const qreal cornerRadius);
}
