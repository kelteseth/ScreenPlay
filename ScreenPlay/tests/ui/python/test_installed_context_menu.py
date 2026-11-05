# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Installed ▸ context menu: right clicking another item while it is open.

Covers TESTS.md 1.34. Only the menu's data and position are checked: with
chuck's synthetic click, a menu reopened during its 220 ms exit transition still
ends up closed, so `opened` can't be asserted after the second click.
"""
from __future__ import annotations

import pytest
from chuck import ChuckClient

MENU = "installedItemContextMenu"


@pytest.mark.asyncio
async def test_right_click_on_another_item_moves_the_open_menu(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("installedItem0", button="right")
        await app.wait(MENU, property="opened", value=True, timeout=5000)
        first = await app.get(MENU, props="x,y")
        title = (await app.get("installedItem3", props="title"))["title"]

        await app.click("installedItem3", button="right")

        second = await app.get(MENU, props="x,y,fileName")
        assert second["fileName"] == title
        assert (second["x"], second["y"]) != (first["x"], first["y"])
