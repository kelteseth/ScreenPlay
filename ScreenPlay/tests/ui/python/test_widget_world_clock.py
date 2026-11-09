# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""widget_analog_clock: the arrows page through every city, both ways.

Driven inside the widget process through its own tester server. A screenshot
of each end is saved for review.
"""
from __future__ import annotations

import asyncio
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import EXAMPLE_WIDGET_ANALOG_CLOCK, MANAGER, child_client, standalone_widget, widget_tester_port
from test_example_widgets import _start_widget


async def _page_until_hidden(widget: ChuckClient, arrow: str) -> None:
    for _ in range(10):
        if not (await widget.get(arrow, props="visible"))["visible"]:
            return
        await widget.click(arrow)
        await asyncio.sleep(0.6)
    pytest.fail(f"{arrow} still shown after paging through every city")


@pytest.mark.asyncio
async def test_arrows_page_to_both_ends(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_widget(app, EXAMPLE_WIDGET_ANALOG_CLOCK)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, "widget_analog_clock")
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)

                await _page_until_hidden(widget, "clockNext")
                await widget.wait("clockView", property="atXEnd", value=True, timeout=2000)
                assert (await widget.get("clockPrevious", props="visible"))["visible"]
                await widget.screenshot(save_to=tmp_path / "world_clock_end.png")

                await _page_until_hidden(widget, "clockPrevious")
                await widget.wait("clockView", property="atXBeginning", value=True, timeout=2000)
                assert (await widget.get("clockNext", props="visible"))["visible"]
                await widget.screenshot(save_to=tmp_path / "world_clock_begin.png")
                print(f"world clock screenshots: {tmp_path}")
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_time_zones_from_settings() -> None:
    """The time zones setting decides the clocks; an unknown zone is left out.
    Runs the widget on its own, without ScreenPlay."""
    settings = {"timeZones": ["Europe/Oslo", "Not/AZone", "Asia/Tokyo"]}
    async with standalone_widget("widget_analog_clock", settings) as widget:
        await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
        await widget.wait("clockView", property="count", value=2, timeout=5000)
