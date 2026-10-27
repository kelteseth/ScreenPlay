# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Browsing the Steam Workshop: scroll a page down, back to the top, and
search. Needs a running Steam; skipped without one.

With SCREENPLAY_RECORD_DIR set, the run is paced like a person and saved as
workshop_browse.mp4 there (see record_window in helpers.py).
"""
from __future__ import annotations

import asyncio
import os

import pytest
from chuck import ChuckClient, ChuckError
from helpers import record_window

# The Workshop grid has no objectName; its cell size is unique to it.
WORKSHOP_GRID = {"cellWidth": 330, "cellHeight": 190}
SEARCH_FIELD = {"placeholderText": 'Search wallpapers, or filter by "tag" using quotes'}
STEP_S = 1.0 if os.environ.get("SCREENPLAY_RECORD_DIR") else 0.0


async def _wait_prop(app: ChuckClient, item: dict, prop: str, value, timeout_s: float = 10) -> None:
    """chuck's wait only takes objectNames, these items have none."""
    for _ in range(int(timeout_s / 0.1)):
        if (await app.get(item, props=prop))[prop] == value:
            return
        await asyncio.sleep(0.1)
    pytest.fail(f"{prop} of {item} never became {value!r}")


async def _scroll_to(app: ChuckClient, target: float, seconds: float = 0.9) -> None:
    """Scrolls the grid to target like a flick: fast first, then easing out.
    The grid's own flick() barely moves, its flickDeceleration is tiny."""
    start = (await app.get(WORKSHOP_GRID, props="contentY"))["contentY"]
    steps = max(1, round(seconds * 60))
    for i in range(1, steps + 1):
        eased = 1 - (1 - i / steps) ** 3
        await app.set(WORKSHOP_GRID, "contentY", start + (target - start) * eased)
        await asyncio.sleep(seconds / steps)


@pytest.mark.asyncio
async def test_browse_and_search(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("Workshop")
        try:
            await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
        except ChuckError:
            pytest.skip("the Workshop did not load (is Steam running?)")
        # Thumbnails load after the items appear.
        await asyncio.sleep(3)

        async with record_window(app, harness_port, "workshop_browse"):
            await asyncio.sleep(STEP_S)
            grid = await app.get(WORKSHOP_GRID, props="height,contentY")
            height, top = grid["height"], grid["contentY"]  # the banner header puts the top below 0
            await _scroll_to(app, top + height)
            assert (await app.get(WORKSHOP_GRID, props="contentY"))["contentY"] > top
            await asyncio.sleep(STEP_S)

            await _scroll_to(app, top)
            assert (await app.get(WORKSHOP_GRID, props="contentY"))["contentY"] == top
            await asyncio.sleep(STEP_S)

            await app.click(SEARCH_FIELD)
            for letter in "nature":
                await app.keys(text=letter)
                await asyncio.sleep(0.12 if STEP_S else 0)
            await app.keys(key="Return")
            await _wait_prop(app, SEARCH_FIELD, "text", "nature", timeout_s=3)
            await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
            assert (await app.get(WORKSHOP_GRID, props="count"))["count"] > 0
            await asyncio.sleep(3 * STEP_S)
