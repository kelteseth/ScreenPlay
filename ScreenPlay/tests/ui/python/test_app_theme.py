# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Settings ▸ Theme: the app follows the operating system's dark mode live.

The system's colour scheme is switched through QStyleHints, which is where
Qt lands when Windows, macOS or the desktop portal report a change.
"""
from __future__ import annotations

import pytest
from chuck import ChuckClient

SETTINGS = "@ScreenPlay/App.settings"
STYLE_HINTS = "@QtQuick/Application.styleHints"
THEME_SYSTEM = 0  # Settings::Theme
THEME_DARK = 1
SCHEME_UNKNOWN = 0  # Qt::ColorScheme, Unknown hands control back to the system
SCHEME_LIGHT = 1
SCHEME_DARK = 2
LIGHT_NAVIGATION = "#ffffff"


async def _navigation_is_light(app: ChuckClient, light: bool) -> None:
    if light:
        await app.wait("navigation", property="color", value=LIGHT_NAVIGATION, timeout=5000)
        return
    for _ in range(50):
        if (await app.get("navigation", props="color"))["color"] != LIGHT_NAVIGATION:
            return
    pytest.fail("the navigation stayed light")


@pytest.mark.asyncio
async def test_app_follows_the_system_theme_live(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await app.invoke(SETTINGS, "setTheme", THEME_SYSTEM)
            for scheme in (SCHEME_DARK, SCHEME_LIGHT, SCHEME_DARK):
                await app.set(STYLE_HINTS, "colorScheme", scheme)
                await _navigation_is_light(app, scheme == SCHEME_LIGHT)

            # A fixed theme ignores the system.
            await app.invoke(SETTINGS, "setTheme", THEME_DARK)
            await app.set(STYLE_HINTS, "colorScheme", SCHEME_LIGHT)
            await _navigation_is_light(app, False)
        finally:
            await app.set(STYLE_HINTS, "colorScheme", SCHEME_UNKNOWN)
            await app.invoke(SETTINGS, "setTheme", THEME_DARK)
