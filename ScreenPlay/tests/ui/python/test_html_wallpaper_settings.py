# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The project.json settings of an HTML wallpaper reach its web page.

The page writes what it received into document.title, which the WebEngineView
exposes as a property, so the test reads the page's view of the values.
"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import child_client, find_index, open_item_drawer, wallpaper_tester_port

FOLDER = "uitest_html_wallpaper"
PAGE = """<html><body><script>
window.addEventListener("screenplaysetting", () => {
    const s = window.screenplaySettings;
    document.title = JSON.stringify([s.speed, s.enabled, s.city, s.names]);
});
</script></body></html>"""


def _add_wallpaper(content_dir: Path) -> None:
    folder = content_dir / FOLDER
    folder.mkdir()
    (folder / "index.html").write_text(PAGE, encoding="utf-8")
    project = {
        "title": "HTML settings",
        "type": "htmlWallpaper",
        "file": "index.html",
        "properties": {
            "Look": {
                "speed": {"type": "slider", "from": 0, "to": 10, "stepSize": 1, "value": 5},
                "enabled": {"type": "bool", "value": True},
                # A number as text must stay text.
                "city": {"type": "text", "value": "123"},
                "names": {"type": "list", "value": ["a", "b"]},
            }
        },
    }
    (folder / "project.json").write_text(json.dumps(project), encoding="utf-8")


@pytest.mark.asyncio
async def test_html_wallpaper_gets_settings(user_content_harness: tuple[int, Path]) -> None:
    port, content_dir = user_content_harness
    _add_wallpaper(content_dir)
    async with ChuckClient(port=port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        await app.keys(key="F5")
        index = None
        for _ in range(40):
            index = await find_index(app, lambda p: str(p["absoluteStoragePath"]).rstrip("/").endswith("/" + FOLDER))
            if index is not None:
                break
            await asyncio.sleep(0.25)
        assert index is not None, "the HTML wallpaper is not in the grid"

        await open_item_drawer(app, index)
        await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
        await app.click("drawerTimelineSelect0")
        await app.click("monitorItem0")
        await app.click("btnLaunchContent")
        await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)
        try:
            async with child_client(await wallpaper_tester_port(app, 0)) as wallpaper:
                # The starting values from project.json, each with its real type.
                await wallpaper.wait(
                    "wallpaperWebView", property="title", value='[5,true,"123",["a","b"]]', timeout=20000
                )

                await app.click("ContentSettings")
                await app.wait("contentSettingsView", property="visible", value=True, timeout=5000)
                await app.wait("stackView", property="busy", value=False, timeout=5000)
                await app.click("contentSettingsTabWallpaper")
                slider = "settingSlider_speed"
                await app.wait(slider, property="visible", value=True, timeout=10000)
                await app.invoke(slider, "increase")

                await wallpaper.wait(
                    "wallpaperWebView", property="title", value='[6,true,"123",["a","b"]]', timeout=10000
                )
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)
