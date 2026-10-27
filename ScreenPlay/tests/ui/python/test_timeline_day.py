# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""A whole day planned on the timeline, the way the homepage shows it:

    00:00 night · 06:00 wake up · 07:00 work · 12:00 lunch · 14:00 work · 18:00 free time

Every section gets its own wallpaper. The wallpaper of the section that
holds the current time must be the one running.

With SCREENPLAY_RECORD_DIR set, the run is paced like a person and saved as
timeline_day.mp4 there (see record_window in helpers.py).
"""
from __future__ import annotations

import asyncio
import datetime as _dt
import os

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_QML_PARTICLES,
    EXAMPLE_VIDEO_ASTRONAUT_VP9,
    EXAMPLE_VIDEO_NEBULA_H264,
    EXAMPLE_VIDEO_SHAPES_AV1,
    MANAGER,
    active_wallpapers,
    find_index_by_example,
    manager_state,
    open_drawer_and_reset,
    record_window,
    show_grid_index_above_drawer,
    wait_timeline_length,
)

HOUR = 3600
# Every split lands at the centre (12:00), and a split next to an existing
# handle is rejected. So 12:00 comes last, and every other boundary is dragged
# away from the centre before the next split.
SPLIT_ORDER = [6, 18, 7, 14, 12]
BOUNDARIES = sorted(SPLIT_ORDER)
SECTIONS = [
    (EXAMPLE_VIDEO_NEBULA_H264, "night"),
    (EXAMPLE_QML_PARTICLES, "wake up"),
    (EXAMPLE_VIDEO_SHAPES_AV1, "work"),
    (EXAMPLE_VIDEO_ASTRONAUT_VP9, "lunch"),
    (EXAMPLE_VIDEO_SHAPES_AV1, "work"),
    (EXAMPLE_VIDEO_NEBULA_H264, "free time"),
]
STEP_S = 1.0 if os.environ.get("SCREENPLAY_RECORD_DIR") else 0.0


async def _handle_seconds(app: ChuckClient, count: int) -> list[int]:
    return [(await app.get(f"drawerTimelineHandle{i}", props="endSeconds"))["endSeconds"] for i in range(count)]


async def _drag_handle_to_hour(app: ChuckClient, handle: str, hour: int) -> None:
    props = await app.get(handle, props="x,lineWidth")
    await app.drag(handle, by=(round(hour / 24 * props["lineWidth"] - props["x"]), 0), steps=20)


@pytest.mark.asyncio
async def test_plan_a_day(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        indices = {}
        for example, _ in SECTIONS:
            if example not in indices:
                indices[example] = await find_index_by_example(app, example)
        if None in indices.values():
            pytest.skip("required example content not present (is it enabled/shipped?)")

        await open_drawer_and_reset(app, indices[EXAMPLE_VIDEO_NEBULA_H264])
        try:
            async with record_window(app, harness_port, "timeline_day"):
                await asyncio.sleep(STEP_S)
                for count, hour in enumerate(SPLIT_ORDER, start=2):
                    await app.click("drawerTimelineAddArea")
                    await wait_timeline_length(app, count)
                    if hour != 12:
                        seconds = await _handle_seconds(app, count - 1)
                        center = min(range(count - 1), key=lambda i: abs(seconds[i] - 12 * HOUR))
                        await _drag_handle_to_hour(app, f"drawerTimelineHandle{center}", hour)
                    await asyncio.sleep(STEP_S)

                shown = EXAMPLE_VIDEO_NEBULA_H264
                for section, (example, _) in enumerate(SECTIONS):
                    # Clicking the item the drawer already shows closes the drawer.
                    if example != shown:
                        await show_grid_index_above_drawer(app, indices[example])
                        await app.click(f"installedItem{indices[example]}")
                        await asyncio.sleep(0.5)
                        shown = example
                    await app.click(f"drawerTimelineSelect{section}")
                    await app.wait("drawerTimelineRoot", property="selectedTimelineIndex", value=section, timeout=5000)
                    await app.click("monitorItem0")
                    await app.click("btnLaunchContent")
                    await asyncio.sleep(STEP_S)
                await asyncio.sleep(2 * STEP_S)

            # The last section ends at the end of the day, not on a handle.
            assert (await _handle_seconds(app, len(BOUNDARIES))) == [h * HOUR for h in BOUNDARIES]

            now = _dt.datetime.now()
            hour_now = now.hour + now.minute / 60
            current = sum(1 for h in BOUNDARIES if hour_now >= h)
            await app.wait(MANAGER, property="activeTimelineIndex", value=current, timeout=10000)
            await app.wait(MANAGER, property="activeWallpaperCounter", value=1, timeout=20000)
            running = active_wallpapers(await manager_state(app))
            assert len(running) == 1 and running[0]["sectionIndex"] == current, running
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
                await app.wait(MANAGER, property="activeWallpaperCounter", value=0, timeout=20000)
