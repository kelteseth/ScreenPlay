# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""A running QML wallpaper can be driven through its own tester server.

The manager starts one in every Qt wallpaper process while it runs under
chuck itself (Godot wallpapers cannot link Qt and have none).
"""
from __future__ import annotations

from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_QML,
    EXAMPLE_QML_AURORA,
    child_client,
    open_example_drawer,
    wallpaper_tester_port,
)

LOADER_READY = 1  # Loader.Ready
SHADER_COMPILED = 0  # ShaderEffect.Compiled


@pytest.mark.asyncio
async def test_qml_wallpaper_exposes_its_window(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await open_example_drawer(app, EXAMPLE_QML)
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)

            port = await wallpaper_tester_port(app, 0)
            async with child_client(port) as wallpaper:
                await wallpaper.wait("wallpaperRoot", timeout=10000)
                await wallpaper.wait("wallpaperLoader", property="status", value=LOADER_READY, timeout=15000)
                shot = tmp_path / "wallpaper_qml.png"
                result = await wallpaper.screenshot(save_to=shot)
                assert result["width"] > 0 and result["height"] > 0
                print(f"wallpaper screenshot: {shot}")
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)


@pytest.mark.asyncio
async def test_plain_frag_shaders_compile_on_load(harness_port: int) -> None:
    """Aurora ships only .frag sources. The wallpaper compiles them when QML
    loads them; without that, Qt Quick cannot use them."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await open_example_drawer(app, EXAMPLE_QML_AURORA)
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)

            port = await wallpaper_tester_port(app, 0)
            async with child_client(port) as wallpaper:
                await wallpaper.wait("wallpaperLoader", property="status", value=LOADER_READY, timeout=15000)
                for name in ("auroraSky", "auroraLights", "auroraLand"):
                    await wallpaper.wait(name, property="status", value=SHADER_COMPILED, timeout=15000)
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)


@pytest.mark.asyncio
async def test_startup_fade_flags_the_fps_limit_off(harness_port: int) -> None:
    """Aurora caps its FPS in project.json. The startup fade must run uncapped,
    so the wallpaper reports fading while the cover fades and stops after."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await open_example_drawer(app, EXAMPLE_QML_AURORA)
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)

            port = await wallpaper_tester_port(app, 0)
            async with child_client(port) as wallpaper:
                await wallpaper.wait("wallpaperRoot", property="fading", value=True, timeout=10000)
                await wallpaper.wait("wallpaperRoot", property="fading", value=False, timeout=5000)
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)
