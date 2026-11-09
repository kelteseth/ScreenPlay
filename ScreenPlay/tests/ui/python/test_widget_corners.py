# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Settings ▸ Widget corner radius: saved, and applied live to running widgets.

The running widget is checked through its own tester server
(helpers.widget_tester_port).
"""
from __future__ import annotations

import asyncio

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_HELLO_WORLD,
    MANAGER,
    child_client,
    sandbox_settings_path,
    widget_tester_port,
)
from test_example_widgets import _start_widget

SETTINGS = "@ScreenPlay/App.settings"
DEFAULT_RADIUS = 8


@pytest.mark.asyncio
async def test_corner_radius_slider_applies_live(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_widget(app, EXAMPLE_WIDGET_HELLO_WORLD)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)

            await app.click("Settings")
            await app.wait("settingsView", timeout=5000)
            slider = await app.get("sliderWidgetCornerRadius", props="value,width")
            before = int(slider["value"])

            # The slider sits below the fold. A drag attempted while the page
            # is still wheel-scrolling is swallowed by the moving Flickable,
            # so once the slider is on screen, let the page settle and drag
            # again. From the centre (16 px) a quarter of the width to the
            # right lands at 24 px.
            offset = (int(slider["width"] / 4), 0)
            for _ in range(20):
                try:
                    await app.drag("sliderWidgetCornerRadius", by=offset, steps=8)
                    break
                except Exception:
                    await app.scroll("settingsView", direction="down", steps=3)
                    await asyncio.sleep(0.3)
            else:
                pytest.fail("could not scroll the corner radius slider into view")
            await asyncio.sleep(1.0)
            await app.drag("sliderWidgetCornerRadius", by=offset, steps=8)
            after = int((await app.get(SETTINGS, props="widgetCornerRadius"))["widgetCornerRadius"])
            assert after != before, "dragging the slider did not change the setting"
            assert 20 <= after <= 28, f"expected about 24 px, got {after}"

            settings_file = sandbox_settings_path()
            if settings_file is not None:
                assert f"WidgetCornerRadius={after}" in settings_file.read_text(encoding="utf-8"), (
                    "corner radius not written to settings.ini"
                )

            port = await widget_tester_port(app, "widget_hello_world")
            async with child_client(port) as widget:
                await widget.wait("widgetEditOutline", property="radius", value=after, timeout=5000)
        finally:
            await app.invoke(SETTINGS, "setWidgetCornerRadius", DEFAULT_RADIUS)
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
