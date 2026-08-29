// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "widgetintegration.h"

#include <QOperatingSystemVersion>
#include <QWindow>

#include <dwmapi.h>
#include <qt_windows.h>

namespace {

// The SDK we build against can be older than the system we run on, so the
// Windows 11 attributes are spelled out instead of relying on the headers.
constexpr DWORD kWindowCornerPreference = 33; // DWMWA_WINDOW_CORNER_PREFERENCE
constexpr DWORD kSystemBackdropType = 38; // DWMWA_SYSTEMBACKDROP_TYPE
constexpr DWORD kCornerRound = 2; // DWMWCP_ROUND
constexpr DWORD kCornerDoNotRound = 1; // DWMWCP_DONOTROUND
constexpr DWORD kBackdropTransientWindow = 3; // DWMSBT_TRANSIENTWINDOW (acrylic)
constexpr DWORD kBackdropNone = 1; // DWMSBT_NONE

HWND handleOf(QWindow* window)
{
    if (!window)
        return nullptr;
    return reinterpret_cast<HWND>(window->winId());
}

/*!
 * DWMWA_SYSTEMBACKDROP_TYPE needs Windows 11 22H2 (build 22621). On Windows
 * micro() carries the build number.
 */
bool hasSystemBackdrop()
{
    return QOperatingSystemVersion::current()
        >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 22621);
}

/*!
 * Windows 10 has no supported blur-behind API. SetWindowCompositionAttribute
 * is undocumented and smears while the window is dragged, so it is only used
 * where nothing better exists.
 */
void setLegacyAccentBlur(HWND hwnd, const bool enabled)
{
    const HINSTANCE hModule = LoadLibrary(TEXT("user32.dll"));
    if (!hModule)
        return;

    struct ACCENTPOLICY {
        int nAccentState;
        int nFlags;
        int nColor;
        int nAnimationId;
    };
    struct WINCOMPATTRDATA {
        int nAttribute;
        PVOID pData;
        ULONG ulDataSize;
    };
    enum class Accent {
        Disabled = 0,
        BlurBehind = 3,
    };

    using pSetWindowCompositionAttribute = BOOL(WINAPI*)(HWND, WINCOMPATTRDATA*);
    const auto SetWindowCompositionAttribute = reinterpret_cast<pSetWindowCompositionAttribute>(
        GetProcAddress(hModule, "SetWindowCompositionAttribute"));

    if (SetWindowCompositionAttribute) {
        const int accent = static_cast<int>(enabled ? Accent::BlurBehind : Accent::Disabled);
        ACCENTPOLICY policy = { accent, 0, 0, 0 };
        WINCOMPATTRDATA data = { 19, &policy, sizeof(ACCENTPOLICY) }; // WCA_ACCENT_POLICY=19
        SetWindowCompositionAttribute(hwnd, &data);
    }

    FreeLibrary(hModule);
}
}

namespace ScreenPlay::WidgetIntegration {

Qt::WindowFlags windowFlags()
{
    // Qt::SplashScreen keeps the widget out of the taskbar without stealing
    // focus. Qt::BypassWindowManagerHint used to be set here as well, but it
    // disables DWM composition effects and per-monitor DPI handling.
    return Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint | Qt::SplashScreen;
}

qreal cornerRadius()
{
    // Matches DWMWCP_ROUND. The Windows 10 accent-blur fallback cannot round
    // its backdrop, so the chrome stays square there to avoid a mismatch.
    return hasSystemBackdrop() ? 8.0 : 0.0;
}

void applyNativeSetup(QWindow* window)
{
    HWND hwnd = handleOf(window);
    if (!hwnd)
        return;

    if (hasSystemBackdrop()) {
        DWORD corner = kCornerRound;
        DwmSetWindowAttribute(hwnd, kWindowCornerPreference, &corner, sizeof(corner));
    }
}

void setBackdropEnabled(QWindow* window, const bool enabled)
{
    HWND hwnd = handleOf(window);
    if (!hwnd)
        return;

    if (!hasSystemBackdrop()) {
        setLegacyAccentBlur(hwnd, enabled);
        return;
    }

    // Acrylic only reaches the client area once the frame is extended into it.
    const MARGINS margins = enabled ? MARGINS { -1, -1, -1, -1 } : MARGINS { 0, 0, 0, 0 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    DWORD backdrop = enabled ? kBackdropTransientWindow : kBackdropNone;
    DwmSetWindowAttribute(hwnd, kSystemBackdropType, &backdrop, sizeof(backdrop));

    DWORD corner = enabled ? kCornerRound : kCornerDoNotRound;
    DwmSetWindowAttribute(hwnd, kWindowCornerPreference, &corner, sizeof(corner));
}
}
