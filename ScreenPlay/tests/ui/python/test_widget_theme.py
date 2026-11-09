# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Settings ▸ Widget theme: one shared background, switched live.

Checked inside the widget processes through their own tester servers.
Screenshots of each widget in both themes are saved for review.
"""
from __future__ import annotations

from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_CALENDAR,
    EXAMPLE_WIDGET_DISK_USAGE,
    EXAMPLE_WIDGET_SUN_MOON,
    MANAGER,
    child_client,
    widget_tester_port,
)
from test_example_widgets import _start_widget

SETTINGS = "@ScreenPlay/App.settings"
THEME_DARK = 1  # Settings::Theme
THEME_LIGHT = 2
PLATE = {THEME_DARK: "#12151c", THEME_LIGHT: "#f4f5f7"}
WIDGETS = {
    EXAMPLE_WIDGET_CALENDAR: "widget_calendar",
    EXAMPLE_WIDGET_DISK_USAGE: "widget_disk_usage",
    EXAMPLE_WIDGET_SUN_MOON: "widget_sun_moon",
}


@pytest.mark.asyncio
async def test_widget_theme_switches_live(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            for count, example in enumerate(WIDGETS, start=1):
                await _start_widget(app, example)
                await app.wait(MANAGER, property="activeWidgetsCounter", value=count, timeout=20000)
            if (await app.get(MANAGER, props="widgetsEditMode"))["widgetsEditMode"]:
                await app.click("miWidgetsEditMode")
            ports = {folder: await widget_tester_port(app, folder) for folder in WIDGETS.values()}

            title_colors = {}
            for theme in (THEME_DARK, THEME_LIGHT):
                await app.invoke(SETTINGS, "setWidgetTheme", theme)
                for folder, port in ports.items():
                    async with child_client(port) as widget:
                        # Widgets fade in once loaded; capture the settled frame.
                        await widget.wait("widgetRoot", property="opacity", value=1, timeout=5000)
                        await widget.wait("widgetPlate", property="color", value=PLATE[theme], timeout=5000)
                        shot = tmp_path / f"{folder}_{'dark' if theme == THEME_DARK else 'light'}.png"
                        await widget.screenshot(save_to=shot)
                        print(f"theme screenshot: {shot}")
                        if folder == "widget_calendar":
                            title_colors[theme] = (await widget.get("calendarTitle", props="color"))["color"]

            assert title_colors[THEME_DARK] != title_colors[THEME_LIGHT], (
                "widget text did not follow the theme", title_colors
            )
        finally:
            await app.invoke(SETTINGS, "setWidgetTheme", THEME_DARK)
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
