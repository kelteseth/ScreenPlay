"""Shipped example content: loaded, individually addressable, non-removable.

ScreenPlay ships example wallpapers/widgets in Content/ (copied next to the
executable at build time). They load into the Installed list tagged with a
ContentTypes::ExampleContent enum so they can be selected by identity, and
they are read-only — the Remove action is hidden and the C++ model refuses to
delete them.
"""
from __future__ import annotations

import asyncio
from pathlib import Path

import pytest
from chuck import ChuckClient, ChuckError
from helpers import (
    EXAMPLE_HTML,
    EXAMPLE_VIDEO_ASTRONAUT_VP9,
    EXAMPLE_VIDEO_NEBULA_H264,
    find_index_by_example,
)


@pytest.mark.asyncio
async def test_example_content_is_shipped_and_addressable(harness_port: int) -> None:
    """The known example wallpapers load and each is findable by its enum tag."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        for example in (EXAMPLE_VIDEO_NEBULA_H264, EXAMPLE_VIDEO_ASTRONAUT_VP9, EXAMPLE_HTML):
            index = await find_index_by_example(app, example)
            assert index is not None, (
                f"example content {example} not loaded — is it shipped next to "
                "the executable and enabled (Settings ▸ Show example content)?"
            )


@pytest.mark.asyncio
async def test_example_content_has_no_remove_action(harness_port: int) -> None:
    """Right-clicking an example shows a disabled entry that says it can't be
    removed (the C++ model additionally refuses deletion as a safety net)."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        index = await find_index_by_example(app, EXAMPLE_VIDEO_NEBULA_H264)
        assert index is not None, "example video content not present"

        await app.click(f"installedItem{index}", button="right")
        await app.wait("installedItemContextMenu", property="visible", value=True, timeout=5000)

        remove = await app.get("removeItem", props="visible,enabled,text")
        assert remove["visible"] is True
        assert remove["enabled"] is False, (
            "shipped example content must not offer a Remove action"
        )
        assert remove["text"] == "Can't remove example content"

        with pytest.raises(ChuckError):
            await app.get("openWorkshopPage", props="visible")


@pytest.mark.asyncio
async def test_example_page_adds_a_copy(user_content_harness: tuple[int, Path], tmp_path: Path) -> None:
    """Create ▸ Example Content lists the examples, and Add copies one into the
    user's content folder, where it can be edited."""
    port, content_dir = user_content_harness
    async with ChuckClient(port=port) as app:
        await app.click("Create")
        await app.wait("exampleContentGridView", property="visible", value=True, timeout=5000)
        # The page fades in after the StackView transition; clicks before that miss.
        await asyncio.sleep(1)
        all_count = (await app.get("exampleContentGridView", props="count"))["count"]
        assert all_count > 0, "no example content listed"

        await app.screenshot(save_to=tmp_path / "example_content.png")
        print(f"screenshot: {tmp_path / 'example_content.png'}")

        await app.click("addExample_wallpaper_godot")
        deadline = asyncio.get_running_loop().time() + 10
        while not any(d.name.startswith("wallpaper_godot_") for d in content_dir.iterdir()):
            assert asyncio.get_running_loop().time() < deadline, "example was not copied"
            await asyncio.sleep(0.2)
