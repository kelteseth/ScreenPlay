# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The project.json settings of a Godot wallpaper on the Configure page.

They share one scrolling list with the Godot controls, which form its header. Sliders keep fractional values: before the
fix the slider stored from/to/value/stepSize as int, so a fog density of 0.57
showed as 0 and a step of 0.05 snapped to whole numbers.
"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from conftest import _find_app
from helpers import MANAGER, sandbox_profile_path

FJORD_FOLDER = "wallpaper_godot_fjord"


def fjord_profile(tmp_path: Path) -> dict:
    fjord = _find_app().parent / "Content" / FJORD_FOLDER
    if not (fjord / "project-v1.zip").is_file():
        pytest.skip(f"{FJORD_FOLDER} has no exported project-v1.zip next to the build")
    wallpaper = {
        "absolutePath": fjord.as_posix(),
        "file": "wallpaper.tscn",
        "fillMode": "Cover",
        "godot3DScale": 0.5,
        "godot3DScaleMode": "Bilinear",
        "godotFps": "Fps24",
        "isLooping": True,
        "monitors": [0],
        "properties": {"Fog": {"fogDensity": 0.57}, "Look": {"fieldOfView": 62}},
        "title": "Fjord Cave",
        "type": "GodotWallpaper",
        "volume": 0,
    }
    section = {"startTime": "00:00:00", "endTime": "23:59:59", "wallpaper": [wallpaper]}
    return {
        "profiles": [{"name": "default", "timelineWallpaper": [section], "widgets": []}],
        "version": "2.0.0",
    }


async def _saved_property(category: str, name: str, expected, timeout_s: float = 5):
    path = sandbox_profile_path()
    deadline = asyncio.get_running_loop().time() + timeout_s
    value = None
    while True:
        try:
            profile = json.loads(path.read_text(encoding="utf-8"))
            wallpaper = profile["profiles"][0]["timelineWallpaper"][0]["wallpaper"][0]
            value = wallpaper["properties"][category][name]
        except (OSError, ValueError, KeyError, IndexError):
            pass
        if value == expected or asyncio.get_running_loop().time() > deadline:
            return value
        await asyncio.sleep(0.2)


@pytest.mark.asyncio
@pytest.mark.parametrize("seeded_profile_harness", [fjord_profile], indirect=True)
async def test_godot_project_settings_keep_fractional_values(seeded_profile_harness: int, tmp_path: Path) -> None:
    async with ChuckClient(port=seeded_profile_harness) as app:
        await app.wait(MANAGER, property="activeWallpaperCounter", value=1, timeout=30000)
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.click("ContentSettings")
        await app.wait("contentSettingsView", property="visible", value=True, timeout=5000)
        await app.wait("stackView", property="busy", value=False, timeout=5000)
        await app.click("contentSettingsTabWallpaper")

        fog = "settingSlider_fogDensity"
        await app.wait(fog, property="visible", value=True, timeout=10000)
        props = await app.get(fog, props="value,stepSize,from,to")
        assert props["value"] == pytest.approx(0.57)
        assert props["stepSize"] == pytest.approx(0.05)
        assert (props["from"], props["to"]) == (0, 3)
        # The Godot controls sit in the list header and load the wallpaper's values.
        scale = await app.get("godot3DScaleSlider", props="value")
        assert scale["value"] == pytest.approx(0.5)
        await app.screenshot(save_to=tmp_path / "godot_settings.png")

        # Loading the page must not write anything back.
        assert await _saved_property("Look", "fieldOfView", 62) == 62

        await app.invoke(fog, "increase")
        assert await _saved_property("Fog", "fogDensity", 0.62) == pytest.approx(0.62)
