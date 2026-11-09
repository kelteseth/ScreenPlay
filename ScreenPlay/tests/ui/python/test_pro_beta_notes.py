# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Pro is free during the beta: the timeline, Godot wallpapers and the Pro window say so."""
from __future__ import annotations

import pytest
from chuck import ChuckClient
from helpers import EXAMPLE_GODOT, EXAMPLE_QML, open_example_drawer


async def _note_mentions_free_and_compiling(app: ChuckClient, button: str) -> None:
    await app.click(button)
    await app.wait(f"{button}Close", property="visible", value=True, timeout=5000)
    text = (await app.get(f"{button}Text", props="text"))["text"]
    assert "1.0" in text and "Linux" in text and "compiling" in text, text
    await app.click(f"{button}Close")
    await app.wait(f"{button}Close", property="visible", value=False, timeout=5000)


@pytest.mark.asyncio
async def test_timeline_note_explains_it_is_free(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        await open_example_drawer(app, EXAMPLE_QML)
        assert not (await app.get("drawerGodotBetaButton", props="visible"))["visible"]
        await _note_mentions_free_and_compiling(app, "drawerTimelineBetaButton")


@pytest.mark.asyncio
async def test_configure_page_timeline_note_explains_it_is_free(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("ContentSettings")
        await app.wait("contentSettingsView", property="visible", value=True, timeout=5000)
        await app.wait("stackView", property="busy", value=False, timeout=5000)
        await app.click("contentSettingsTabWallpaper")
        await app.wait("contentSettingsTabWallpaper", property="checked", value=True, timeout=3000)
        await _note_mentions_free_and_compiling(app, "settingsTimelineBetaButton")


@pytest.mark.asyncio
async def test_godot_note_explains_it_is_free(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        await open_example_drawer(app, EXAMPLE_GODOT)
        await app.wait("drawerGodotBetaButton", property="visible", value=True, timeout=5000)
        await _note_mentions_free_and_compiling(app, "drawerGodotBetaButton")


@pytest.mark.asyncio
async def test_pro_window_says_pro_is_free_during_beta(harness_port: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        await app.click("btnPremiumPopup")
        await app.wait("proPopupBadge", property="text", value="FREE DURING BETA", timeout=5000)
