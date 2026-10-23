# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Installed filter tabs: All / Videos / QML / HTML / Godot / Widgets.

Covers TESTS.md 1.3. Each tab narrows the grid to its content types (see
Util::getSearchTypeFromInstalledType). The shipped example content has at
least one item of every type, so every tab must show something.
"""
from __future__ import annotations

import asyncio

import pytest
from chuck import ChuckClient
from helpers import (
    TYPE_GIF_WALLPAPER,
    TYPE_GODOT_WALLPAPER,
    TYPE_HTML_WALLPAPER,
    TYPE_HTML_WIDGET,
    TYPE_QML_WALLPAPER,
    TYPE_QML_WIDGET,
    TYPE_VIDEO_WALLPAPER,
    TYPE_WEBSITE_WALLPAPER,
)

FILTER_TABS = {
    "installedTabVideos": {TYPE_VIDEO_WALLPAPER, TYPE_GIF_WALLPAPER},
    "installedTabQML": {TYPE_QML_WALLPAPER},
    "installedTabHTML": {TYPE_HTML_WALLPAPER, TYPE_WEBSITE_WALLPAPER},
    "installedTabGodot": {TYPE_GODOT_WALLPAPER},
    "installedTabWidgets": {TYPE_QML_WIDGET, TYPE_HTML_WIDGET},
}


async def _grid_count(app: ChuckClient) -> int:
    return (await app.get("gridView", props="count"))["count"]


async def _visible_types(app: ChuckClient, count: int) -> list[int]:
    """Types of all instantiated delegates. GridView only creates the ones in
    view, so this may cover fewer than count items."""
    types = []
    for i in range(count):
        try:
            types.append((await app.get(f"installedItem{i}", props="type"))["type"])
        except Exception:
            break
    return types


async def _select_tab(app: ChuckClient, tab: str) -> int:
    await app.click(tab)
    # The grid fades out for 100 ms before the filter applies; then let the
    # delegates rebuild.
    await asyncio.sleep(0.3)
    return await _grid_count(app)


@pytest.mark.asyncio
async def test_filter_tabs_show_only_matching_types(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        # The tab bar slides in from y=-115 when Installed activates; clicking
        # mid-slide can land on the main navigation underneath instead.
        await app.wait("installedNavigation", property="y", value=0, timeout=5000)
        total = await _grid_count(app)
        assert total > 0

        per_tab = {}
        for tab, allowed in FILTER_TABS.items():
            count = await _select_tab(app, tab)
            assert count > 0, f"{tab}: no items, but example content has this type"
            types = await _visible_types(app, count)
            assert types, f"{tab}: no delegates instantiated"
            wrong = [t for t in types if t not in allowed]
            assert not wrong, f"{tab}: shows types {wrong}, allowed {sorted(allowed)}"
            per_tab[tab] = count

        # Every content type belongs to exactly one tab.
        assert sum(per_tab.values()) == total, f"tab counts {per_tab} != All ({total})"

        assert await _select_tab(app, "installedTabAll") == total
