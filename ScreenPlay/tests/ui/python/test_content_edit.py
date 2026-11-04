# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Installed ▸ context menu ▸ Edit…: edit a user item's metadata.

Covers TESTS.md 1.19–1.21. Edit… is only offered for the user's own content:
shipped examples are read-only and Workshop items are rewritten by Steam. The
editing tests never touch Content/: they run the app against a temporary user
content folder (user_content_harness) and edit a fresh copy of an example
widget placed there. Capturing a new preview image is not covered, it needs a
rendered frame of the item and is visual-only.
"""
from __future__ import annotations

import asyncio
import hashlib
import json
import shutil
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_USER_INSTALLED,
    EXAMPLE_WIDGET_HELLO_WORLD,
    find_index,
    find_index_by_example,
)

SOURCE_WIDGET = Path(__file__).resolve().parents[4] / "Content" / "widget_hello_world"
# Differs from every Content/ folder, so the copy never shadows an example.
COPY_FOLDER = "uitest_edit_widget"


def _copy_widget(content_dir: Path) -> Path:
    dest = content_dir / COPY_FOLDER
    # shutil.copy (not copy2) gives fresh mtimes, so the copy sorts to the top
    # of the install-date-desc grid where its delegate is instantiated.
    shutil.copytree(SOURCE_WIDGET, dest, copy_function=shutil.copy)
    return dest


def _digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


async def _reload_and_find_copy(app: ChuckClient) -> int:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.keys(key="F5")
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    for _ in range(25):
        index = await find_index(
            app, lambda p: p["absoluteStoragePath"].rstrip("/").endswith("/" + COPY_FOLDER)
        )
        if index is not None:
            return index
        await asyncio.sleep(0.2)
    pytest.fail("copied widget did not show up in the Installed grid after F5")


async def _open_edit_popup(app: ChuckClient, index: int) -> None:
    example = (await app.get(f"installedItem{index}", props="exampleContent"))["exampleContent"]
    assert example == EXAMPLE_USER_INSTALLED
    await app.click(f"installedItem{index}", button="right")
    await app.wait("installedItemContextMenu", property="visible", value=True, timeout=5000)
    await app.wait("editContent", property="visible", value=True, timeout=5000)
    await app.click("editContent")
    await app.wait("contentEditPopup", property="opened", value=True, timeout=5000)


# SPCore.TextField is a ColumnLayout around the real TextField; focus has to
# go to the inner one (the only item in it with selectByMouse).
TITLE_INPUT = {"selectByMouse": True}


async def _replace_title(app: ChuckClient, title: str) -> None:
    await app.keys(TITLE_INPUT, root="contentEditTitle", shortcut="Ctrl+A")
    await app.keys(TITLE_INPUT, root="contentEditTitle", text=title)
    assert (await app.get("contentEditTitle", props="text"))["text"] == title


@pytest.mark.asyncio
async def test_edit_is_disabled_for_example_content(harness_port: int) -> None:
    """Shipped examples show a disabled entry that says they can't be edited."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        index = await find_index_by_example(app, EXAMPLE_WIDGET_HELLO_WORLD)
        if index is None:
            pytest.skip("example widget not present")
        await app.click(f"installedItem{index}", button="right")
        await app.wait("installedItemContextMenu", property="visible", value=True, timeout=5000)
        edit = await app.get("editContent", props="visible,enabled,text")
        assert edit["visible"] is True
        assert edit["enabled"] is False
        assert edit["text"] == "Can't edit example content"


@pytest.mark.asyncio
async def test_edit_save_writes_title(user_content_harness: tuple[int, Path]) -> None:
    """Edit… ▸ new title ▸ Save writes project.json and the grid shows it."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    new_title = "UI test edited title"
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _open_edit_popup(app, index)
        await _replace_title(app, new_title)
        await app.click("contentEditSave")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)

        project = json.loads((copy / "project.json").read_text(encoding="utf-8"))
        assert project["title"] == new_title
        assert project["type"] == "qmlWidget", "Save must keep untouched fields"

        # The file watcher reloads the list after the project.json write.
        for _ in range(30):
            if await find_index(app, lambda p: p["title"] == new_title) is not None:
                break
            await asyncio.sleep(0.2)
        else:
            pytest.fail("grid never showed the edited title")


@pytest.mark.asyncio
async def test_edit_cancel_changes_nothing(user_content_harness: tuple[int, Path]) -> None:
    """Edit… ▸ new title ▸ Cancel leaves project.json and preview.png as they were."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    project_before = _digest(copy / "project.json")
    preview_before = _digest(copy / "preview.png")
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _open_edit_popup(app, index)
        await _replace_title(app, "should not be saved")
        await app.click("contentEditCancel")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)
        await asyncio.sleep(0.5)

    assert _digest(copy / "project.json") == project_before
    assert _digest(copy / "preview.png") == preview_before
