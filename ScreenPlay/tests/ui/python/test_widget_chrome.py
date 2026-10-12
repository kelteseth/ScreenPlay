# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Widget edit chrome follows the corner radius, inside the widget's own window.

Driven through the tester server the manager starts in every widget process
while it runs under chuck itself (see helpers.widget_tester_port).
"""
from __future__ import annotations

from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_HELLO_WORLD,
    MANAGER,
    child_client,
    widget_tester_port,
)
from test_example_widgets import _start_widget

SETTINGS = "@ScreenPlay/App.settings"
CHROME_HEIGHT = 26
NAV_INSET_MIN = 4
CLOSE_INSET = 3
GRIP_INSET = 4


@pytest.mark.asyncio
async def test_edit_chrome_is_concentric_with_the_window_corner(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_widget(app, EXAMPLE_WIDGET_HELLO_WORLD)
            await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=20000)
            port = await widget_tester_port(app, "widget_hello_world")

            async with child_client(port) as widget:
                await widget.wait("widgetChrome", timeout=10000)
                for radius in (0, 8, 16, 32):
                    await app.invoke(SETTINGS, "setWidgetCornerRadius", radius)
                    await widget.wait("widgetEditOutline", property="radius", value=radius, timeout=5000)

                    chrome = await widget.get("widgetChrome", props="navRadius,navInset")
                    nav_radius = chrome["navRadius"]
                    nav_inset = chrome["navInset"]
                    # The bar's corner must not reach past the window's: a
                    # corner inset by d needs radius >= r - d, and is exactly
                    # concentric until the bar is a full pill.
                    assert nav_inset >= NAV_INSET_MIN
                    assert nav_inset + nav_radius >= radius, (radius, chrome)
                    assert nav_radius <= CHROME_HEIGHT / 2
                    if radius - NAV_INSET_MIN <= CHROME_HEIGHT / 2:
                        assert nav_inset + nav_radius == max(radius, NAV_INSET_MIN), (radius, chrome)

                    background = await widget.get("widgetNavBackground", props="radius")
                    assert background["radius"] == nav_radius
                    close = await widget.get("widgetCloseButton", props="radius")
                    assert close["radius"] == max(0, nav_radius - CLOSE_INSET)
                    grip = await widget.get("widgetResizeGrip", props="arcRadius")
                    assert grip["arcRadius"] == max(0, radius - GRIP_INSET)

                    shot = tmp_path / f"widget_chrome_r{radius}.png"
                    await widget.screenshot(save_to=shot)
                    print(f"chrome screenshot: {shot}")
        finally:
            await app.invoke(SETTINGS, "setWidgetCornerRadius", 8)
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
