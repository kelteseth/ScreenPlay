# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Content folders: what the Installed menu offers per folder, the Settings rows,
and the one-time move of the user's own items out of the Workshop folder."""

from __future__ import annotations

import asyncio
import json
import shutil
from pathlib import Path

import pytest
from chuck import ChuckClient
from conftest import _run_app, _write_ini_value
from helpers import find_index, sandbox_settings_path

SOURCE_WIDGET = Path(__file__).resolve().parents[4] / "Content" / "widget_hello_world"
WORKSHOP_ID = "2968713114"


def _add_item(root: Path, folder: str, workshop_id: str | None) -> Path:
    dest = root / folder
    # shutil.copy (not copy2) gives fresh mtimes, so the item sorts to the top.
    shutil.copytree(SOURCE_WIDGET, dest, copy_function=shutil.copy)
    if workshop_id:
        project_path = dest / "project.json"
        project = json.loads(project_path.read_text(encoding="utf-8"))
        project["workshopid"] = workshop_id
        project_path.write_text(json.dumps(project), encoding="utf-8")
    return dest


async def _reload_and_open_menu(app: ChuckClient, folder: str) -> None:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.keys(key="F5")
    await app.wait("gridView", property="moving", value=False, timeout=5000)
    index = None
    for _ in range(40):
        index = await find_index(app, lambda p: str(p["absoluteStoragePath"]).endswith("/" + folder))
        if index is not None:
            break
        await asyncio.sleep(0.25)
    assert index is not None, f"{folder} not in the grid"
    await app.click(f"installedItem{index}", button="right")
    await app.wait("installedItemContextMenu", property="visible", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_steam_download_is_read_only(user_content_harness: tuple[int, Path]) -> None:
    port, content_dir = user_content_harness
    _add_item(content_dir.parent / "workshop", WORKSHOP_ID, WORKSHOP_ID)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, WORKSHOP_ID)
        edit = await app.get("editContent", props="enabled,text")
        assert edit["enabled"] is False
        assert edit["text"] == "Can't edit Workshop downloads"
        remove = await app.get("removeItem", props="enabled,text")
        assert remove["enabled"] is False
        assert remove["text"] == "Remove via Workshop"
        assert (await app.get("openWorkshopPage", props="visible"))["visible"] is True


@pytest.mark.asyncio
async def test_own_uploaded_item_stays_editable(user_content_harness: tuple[int, Path]) -> None:
    """Uploading writes the Workshop id into the user's own folder."""
    port, content_dir = user_content_harness
    _add_item(content_dir, "2026_11_04_163000", WORKSHOP_ID)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, "2026_11_04_163000")
        edit = await app.get("editContent", props="enabled,text")
        assert edit["enabled"] is True
        assert edit["text"] == "Edit project settings"
        remove = await app.get("removeItem", props="enabled,text")
        assert remove["enabled"] is True
        assert remove["text"] == "Remove Item"
        assert (await app.get("openWorkshopPage", props="visible"))["visible"] is True


@pytest.mark.asyncio
async def test_settings_lists_the_three_folders(user_content_harness: tuple[int, Path]) -> None:
    port, content_dir = user_content_harness
    async with ChuckClient(port=port) as app:
        await app.click("Settings")
        await app.wait("settingUserContentPath", property="visible", value=True, timeout=5000)
        user = await app.get("settingUserContentPath", props="text")
        assert Path(user["text"]) == content_dir
        steam = await app.get("settingSteamContentPath", props="text")
        assert Path(steam["text"]) == content_dir.parent / "workshop"
        assert (await app.get("settingExampleContentPath", props="text"))["text"].endswith("Content")
        for row in ("settingSteamContent", "settingUserContent", "settingExampleContent"):
            assert (await app.get(f"{row}CheckBox", props="checked"))["checked"] is True


@pytest.mark.asyncio
async def test_old_own_items_move_out_of_the_workshop_folder(tmp_path: Path) -> None:
    """Old Steam builds saved everything in the Workshop folder. Downloads stay,
    own items move and the timeline's path follows."""
    settings = sandbox_settings_path()
    if settings is None:
        pytest.skip("isolated appdata path is only known on Windows")
    workshop = tmp_path / "workshop"
    workshop.mkdir()
    _add_item(workshop, WORKSHOP_ID, WORKSHOP_ID)
    own = _add_item(workshop, "04112026163000", None)
    user_folder = settings.parent / "Content"
    shutil.rmtree(user_folder, ignore_errors=True)

    original = settings.read_bytes() if settings.is_file() else None
    _write_ini_value(settings, "ScreenPlayContentPath", workshop.as_posix())
    _write_ini_value(settings, "SteamWorkshopPath", workshop.as_posix())
    try:
        with _run_app() as port:
            async with ChuckClient(port=port) as app:
                await app.wait("installedContentMigrationPopup", property="visible", value=False, timeout=20000)
                await app.wait("gridView", property="visible", value=True, timeout=10000)
                assert not own.exists()
                assert (user_folder / own.name / "project.json").is_file()
                assert (workshop / WORKSHOP_ID / "project.json").is_file()
                index = await find_index(app, lambda p: str(p["absoluteStoragePath"]).endswith("/" + own.name))
                assert index is not None, "moved item not in the grid"
        assert user_folder.as_posix() in settings.read_text(encoding="utf-8")
    finally:
        shutil.rmtree(user_folder, ignore_errors=True)
        if original is None:
            settings.unlink(missing_ok=True)
        else:
            settings.write_bytes(original)
