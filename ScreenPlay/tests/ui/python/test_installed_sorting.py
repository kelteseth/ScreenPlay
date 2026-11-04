# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Favorites and the Last used / Most used sort modes of the Installed page."""
from __future__ import annotations

import asyncio
import sqlite3
from contextlib import closing
from pathlib import Path

import pytest
from chuck import ChuckClient
from conftest import _run_app, _sandbox_content_path
from helpers import (
    EXAMPLE_QML,
    EXAMPLE_QML_AURORA,
    child_client,
    open_example_drawer,
    sandbox_profile_path,
    widget_tester_port,
)

SORT_LAST_USED = 1
SORT_MOST_USED = 2


async def _ready(app: ChuckClient) -> None:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.wait("installedNavigation", property="y", value=0, timeout=5000)


async def _folder(app: ChuckClient, index: int) -> str:
    return (await app.get(f"installedItem{index}", props="folderName"))["folderName"]


async def _count(app: ChuckClient) -> int:
    return (await app.get("gridView", props="count"))["count"]


async def _select_sort_mode(app: ChuckClient, mode: int) -> None:
    await app.click("installedSortMode")
    await asyncio.sleep(0.3)
    await app.click(f"installedSortMode{mode}")
    await asyncio.sleep(0.3)


@pytest.mark.asyncio
async def test_favorite_is_pinned_and_listed_in_favorites_tab(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _ready(app)
        total = await _count(app)
        assert total > 2

        await app.click("installedTabFavorites")
        await app.wait("installedNoFavorites", property="visible", value=True, timeout=3000)
        await app.click("installedTabAll")
        await asyncio.sleep(0.3)

        favorite = await _folder(app, 2)
        await app.click("btnFavorite2")
        await app.wait("installedItem0", property="folderName", value=favorite, timeout=3000)
        assert (await app.get("installedItem0", props="isFavorite"))["isFavorite"] is True

        # Still on top after flipping the sort direction.
        await app.click("installedSortOrder")
        await asyncio.sleep(0.3)
        assert await _folder(app, 0) == favorite

        await app.click("installedTabFavorites")
        await asyncio.sleep(0.3)
        assert await _count(app) == 1
        assert await _folder(app, 0) == favorite

        await app.click("btnFavorite0")
        await app.wait("installedNoFavorites", property="visible", value=True, timeout=3000)

        await app.click("installedTabAll")
        await asyncio.sleep(0.3)
        assert await _count(app) == total


@pytest.mark.asyncio
async def test_sort_mode_change_does_not_move_the_search_field(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _ready(app)

        async def geometry() -> dict:
            return await app.get("installedSortMode", props="x,width")

        before = await geometry()
        for mode in (SORT_MOST_USED, SORT_LAST_USED):
            await _select_sort_mode(app, mode)
            assert await geometry() == before


@pytest.mark.asyncio
async def test_started_widget_sorts_first_by_last_used_and_most_used(harness_port: int, tmp_path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _ready(app)
        await app.click("installedTabWidgets")
        await asyncio.sleep(0.3)
        assert await _count(app) > 1

        started_index = await _count(app) - 1
        if started_index > 3:
            started_index = 3
        started = await _folder(app, started_index)

        await app.hover(f"installedItem{started_index}")
        await app.click("btnStartWidget", root=f"installedItem{started_index}")

        # The new window takes focus when it appears, which would close an open
        # dropdown.
        async with child_client(await widget_tester_port(app, started)) as widget:
            await widget.wait("widgetRoot", property="opacity", value=1, timeout=15000)

        await _select_sort_mode(app, SORT_LAST_USED)
        await app.wait("installedItem0", property="folderName", value=started, timeout=15000)

        await _select_sort_mode(app, SORT_MOST_USED)
        await app.screenshot(save_to=tmp_path / "sort_most_used.png")
        await app.wait("installedSortMode", property="currentText", value="Most used this month", timeout=3000)


@pytest.mark.asyncio
async def test_favorites_on_top_can_be_turned_off(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _ready(app)
        first = await _folder(app, 0)
        favorite = await _folder(app, 2)
        await app.click("btnFavorite2")
        await app.wait("installedItem0", property="folderName", value=favorite, timeout=3000)

        await app.click("installedSortMode")
        await asyncio.sleep(0.3)
        await app.click("installedFavoritesOnTop")
        await app.wait("installedItem0", property="folderName", value=first, timeout=3000)
        assert await _folder(app, 2) == favorite
        assert (await app.get("installedItem2", props="isFavorite"))["isFavorite"] is True


@pytest.mark.asyncio
async def test_no_favorites_state_only_shows_without_favorites(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _ready(app)
        await app.click("btnFavorite0")
        await app.click("installedTabFavorites")
        await asyncio.sleep(0.3)
        assert (await app.get("installedNoFavorites", props="visible"))["visible"] is False

        await app.keys("installedSearch", text="no item has this title")
        await app.wait("gridView", property="count", value=0, timeout=3000)
        assert (await app.get("installedNoFavorites", props="visible"))["visible"] is False

        await app.keys("installedSearch", shortcut="Ctrl+A")
        await app.keys("installedSearch", key="Backspace")
        await app.wait("gridView", property="count", value=1, timeout=3000)
        await app.click("btnFavorite0")
        await app.wait("installedNoFavorites", property="visible", value=True, timeout=3000)


def _sessions() -> list[tuple[str, int, int]]:
    db = sandbox_profile_path().parent / "content_usage.sqlite"
    with closing(sqlite3.connect(f"file:{db}?mode=ro", uri=True)) as connection:
        return connection.execute("SELECT folder_name, started_at, ended_at FROM sessions ORDER BY id").fetchall()


async def _launch_on_first_monitor(app: ChuckClient, example: int) -> str:
    index = await open_example_drawer(app, example)
    folder = await _folder(app, index)
    await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
    await app.click("drawerTimelineSelect0")
    await app.click("monitorItem0")
    await app.click("btnLaunchContent")
    await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)
    return folder


@pytest.mark.asyncio
async def test_wallpaper_live_replace_starts_a_new_session(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            first = await _launch_on_first_monitor(app, EXAMPLE_QML)
            for _ in range(100):
                if [row[0] for row in _sessions()] == [first]:
                    break
                await asyncio.sleep(0.1)
            assert [row[0] for row in _sessions()] == [first]

            second = await _launch_on_first_monitor(app, EXAMPLE_QML_AURORA)
            for _ in range(100):
                if [row[0] for row in _sessions()] == [first, second]:
                    break
                await asyncio.sleep(0.1)
            assert [row[0] for row in _sessions()] == [first, second]
        finally:
            await app.click("miCloseAll")


def test_favorite_and_sort_mode_survive_restart(tmp_path: Path) -> None:
    async def favorite_third_item(port: int) -> str:
        async with ChuckClient(port=port) as app:
            await _ready(app)
            folder = await _folder(app, 2)
            await app.click("btnFavorite2")
            await app.wait("installedItem0", property="folderName", value=folder, timeout=3000)
            await _select_sort_mode(app, SORT_LAST_USED)
            await app.click("installedSortMode")
            await asyncio.sleep(0.3)
            await app.click("installedFavoritesOnTop")
            await app.wait("installedItem0", property="isFavorite", value=False, timeout=3000)
            return folder

    async def check(port: int, folder: str) -> None:
        async with ChuckClient(port=port) as app:
            await _ready(app)
            assert await _folder(app, 0) != folder
            await app.click("installedSortMode")
            await asyncio.sleep(0.3)
            assert (await app.get("installedFavoritesOnTop", props="checked"))["checked"] is False
            await app.click("installedFavoritesOnTop")
            await app.wait("installedItem0", property="folderName", value=folder, timeout=3000)
            assert (await app.get("installedItem0", props="isFavorite"))["isFavorite"] is True
            text = (await app.get("installedSortMode", props="currentText"))["currentText"]
            assert text == "Last used"

    content_dir = tmp_path / "content"
    content_dir.mkdir()
    with _sandbox_content_path(content_dir):
        with _run_app() as port:
            folder = asyncio.run(favorite_third_item(port))
        # Passing the profile on is what keeps the usage database.
        with _run_app(sandbox_profile_path().read_bytes()) as port:
            asyncio.run(check(port, folder))
