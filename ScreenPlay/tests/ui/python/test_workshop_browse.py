# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Browsing the Steam Workshop: scroll a page down, back to the top, and
search. Needs a running Steam; skipped without one.

With SCREENPLAY_RECORD_DIR set, the run is paced like a person and saved as
workshop_browse.mp4 there (see record_window in helpers.py).
"""
from __future__ import annotations

import asyncio
import os
from pathlib import Path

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


async def _wait_count(app: ChuckClient, predicate, timeout_s: float = 30) -> int:
    count = -1
    for _ in range(int(timeout_s / 0.2)):
        count = (await app.get(WORKSHOP_GRID, props="count"))["count"]
        if predicate(count):
            return count
        await asyncio.sleep(0.2)
    pytest.fail(f"the grid count never matched, last was {count}")


@pytest.mark.asyncio
async def test_filter_by_content_type(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("Workshop")
        try:
            await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
        except ChuckError:
            pytest.skip("the Workshop did not load (is Steam running?)")
        everything = await _wait_count(app, lambda n: n > 0)

        await app.click("workshopTabWidgets")
        await _wait_count(app, lambda n: n < everything)

        await app.click("workshopTabWallpapers")
        await _wait_count(app, lambda n: n >= everything)

        await app.click("workshopTabHTML")
        await _wait_count(app, lambda n: 0 < n < everything)
        await app.screenshot(save_to=tmp_path / "workshop_filter.png")

        await app.click("workshopTabAll")
        await _wait_count(app, lambda n: n >= everything)


async def _assert_stays_at(app: ChuckClient, content_y: float, loaded) -> None:
    """Samples while the results load, so a jump that is undone later still fails."""
    settled = 0
    for _ in range(300):
        grid = await app.get(WORKSHOP_GRID, props="contentY,count")
        assert grid["contentY"] == content_y
        settled = settled + 1 if loaded(grid["count"]) else 0
        if settled == 10:
            return
        await asyncio.sleep(0.05)
    pytest.fail("the results never loaded")


@pytest.mark.asyncio
async def test_filter_keeps_scroll_position(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("Workshop")
        try:
            await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
        except ChuckError:
            pytest.skip("the Workshop did not load (is Steam running?)")
        everything = await _wait_count(app, lambda n: n > 0)

        top = (await app.get(WORKSHOP_GRID, props="contentY"))["contentY"]
        scrolled = top + 300
        await _scroll_to(app, scrolled, seconds=0.2)

        # The Widgets tab has few results, the shortest list the footer has to pad.
        await app.click("workshopTabWidgets")
        await _assert_stays_at(app, scrolled, lambda n: n < everything)

        await app.click("workshopTabAll")
        await _assert_stays_at(app, scrolled, lambda n: n >= everything)


@pytest.mark.asyncio
async def test_profile_filter(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("Workshop")
        try:
            await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
        except ChuckError:
            pytest.skip("the Workshop did not load (is Steam running?)")

        # The filter of the main page must not carry over to the profile.
        await app.click("workshopTabWidgets")
        await asyncio.sleep(2)
        await app.click("btnSteamProfile")
        await app.wait("profileGridView", property="visible", value=True, timeout=10000)
        await asyncio.sleep(3)
        everything = (await app.get("profileGridView", props="count"))["count"]
        subscribers = (await app.get("lblProfileSubscribers", props="text"))["text"]
        assert (await app.get("profileTabAll", props="checked"))["checked"]

        await app.click("profileTabWidgets")
        await asyncio.sleep(3)
        await app.screenshot(save_to=tmp_path / "profile_filter.png")
        assert (await app.get("profileGridView", props="count"))["count"] <= everything
        assert (await app.get("lblProfileSubscribers", props="text"))["text"] == subscribers

        await app.click("profileTabAll")
        await asyncio.sleep(3)
        assert (await app.get("profileGridView", props="count"))["count"] == everything
        assert (await app.get("lblProfileSubscribers", props="text"))["text"] == subscribers


async def _open_workshop(app: ChuckClient) -> None:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.click("Workshop")
    try:
        await app.wait("workshopItem0", property="visible", value=True, timeout=30000)
    except ChuckError:
        pytest.skip("the Workshop did not load (is Steam running?)")


async def _search(app: ChuckClient, text: str) -> None:
    await app.click(SEARCH_FIELD)
    await app.keys(text=text)
    await app.keys(key="Return")


@pytest.mark.asyncio
async def test_long_banner_title_stays_inside_the_page(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_workshop(app)
        await _search(app, "apocolyptic nature 1080p 60fps")
        await asyncio.sleep(3)
        await app.screenshot(save_to=tmp_path / "banner_title.png")
        title = await app.get("workshopBannerTitle", props="width,truncated")
        grid_width = (await app.get(WORKSHOP_GRID, props="width"))["width"]
        assert title["width"] <= grid_width - 100


async def _sort_by_publication_date(app: ChuckClient) -> None:
    await app.click("cbWorkshopSort")
    await asyncio.sleep(0.5)
    await app.click("workshopSortOption1")


async def _first_item_after_loading(app: ChuckClient) -> str:
    await asyncio.sleep(3)
    return (await app.get("workshopItem0", props="name"))["name"]


@pytest.mark.asyncio
async def test_changing_the_sort_keeps_the_search_text(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_workshop(app)
        await _search(app, "zzqqxxnomatchzzqqxx")
        await _wait_count(app, lambda n: n == 0)

        await _sort_by_publication_date(app)
        await asyncio.sleep(3)
        assert (await app.get(WORKSHOP_GRID, props="count"))["count"] == 0


@pytest.mark.asyncio
async def test_a_new_search_keeps_the_sort(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_workshop(app)
        await _search(app, "nature")
        by_trend = await _first_item_after_loading(app)

        await _sort_by_publication_date(app)
        by_date = await _first_item_after_loading(app)
        if by_date == by_trend:
            pytest.skip("both sort orders start with the same item")

        await app.click(SEARCH_FIELD)
        await app.keys(key="Return")
        assert await _first_item_after_loading(app) == by_date


@pytest.mark.asyncio
async def test_quoted_tag_search_loads_the_next_page(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_workshop(app)
        await _search(app, '"videoWallpaper"')
        first_page = await _wait_count(app, lambda n: n >= 50)

        for _ in range(4):
            grid = await app.get(WORKSHOP_GRID, props="contentHeight,height,originY")
            await app.set(WORKSHOP_GRID, "contentY", grid["originY"] + grid["contentHeight"] - grid["height"])
            await asyncio.sleep(1)
        await _wait_count(app, lambda n: n > first_page)


@pytest.mark.asyncio
async def test_filter_applies_to_the_next_page(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_workshop(app)
        await app.click("workshopTabQML")
        qml_only = await _wait_count(app, lambda n: 0 < n < 50)

        grid = await app.get(WORKSHOP_GRID, props="contentHeight,height,originY")
        await app.set(WORKSHOP_GRID, "contentY", grid["originY"] + grid["contentHeight"] - grid["height"])
        await asyncio.sleep(2)
        assert (await app.get(WORKSHOP_GRID, props="count"))["count"] == qml_only
