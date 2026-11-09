# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Content folders: what the Installed menu offers per folder, the Settings rows,
and the one-time move of the user's own items out of the Workshop folder."""

from __future__ import annotations

import asyncio
import json
import os
import shutil
import time
from pathlib import Path

import pytest
from chuck import ChuckClient
from chuck.client import ChuckError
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
async def test_badges_tell_workshop_download_from_local_copy(user_content_harness: tuple[int, Path], tmp_path: Path) -> None:
    port, content_dir = user_content_harness
    _add_item(content_dir.parent / "workshop", WORKSHOP_ID, WORKSHOP_ID)
    _add_item(content_dir, "own_published", WORKSHOP_ID)
    _add_item(content_dir, "own_unpublished", None)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, "own_unpublished")
        await app.keys(key="Escape")

        async def badge(folder: str) -> dict:
            index = await find_index(app, lambda p: str(p["absoluteStoragePath"]).endswith("/" + folder))
            assert index is not None, f"{folder} not in the grid"
            return await app.get(f"contentSourceBadge{index}", props="visible,readOnly,label")

        download = await badge(WORKSHOP_ID)
        assert download["visible"] is True
        assert download["readOnly"] is True
        assert download["label"] == "Workshop · read only"

        own = await badge("own_published")
        assert own["visible"] is True
        assert own["readOnly"] is False
        assert own["label"] == "Local · editable"

        assert (await badge("own_unpublished"))["visible"] is False

        # Over the card: dark backgrounds behind both icons, still no text.
        # Over the badge itself: the text.
        # The grid reloads once after the items were added, which recreates the cards.
        await asyncio.sleep(2)
        await app.hover("Installed")
        index = await find_index(app, lambda p: str(p["absoluteStoragePath"]).endswith("/" + WORKSHOP_ID))
        await app.hover(f"installedItem{index}")
        # Both icons fade in together instead of jumping to full opacity.
        icons = {f"typeBadge{index}Icon", f"contentSourceBadge{index}Icon"}
        faded = set()
        for _ in range(30):
            for icon in icons:
                if 0.3 < (await app.get(icon, props="opacity"))["opacity"] < 0.99:
                    faded.add(icon)
            if faded == icons:
                break
        assert faded == icons, f"no fade seen on {icons - faded}"
        await app.wait(f"typeBadge{index}Background", property="opacity", value=1, timeout=3000)
        await app.wait(f"contentSourceBadge{index}Background", property="opacity", value=1, timeout=3000)
        type_background = await app.get(f"typeBadge{index}Background", props="color,width,height,radius")
        badge_background = await app.get(f"contentSourceBadge{index}Background", props="color,width,height,radius")
        for key in ("color", "width", "height", "radius"):
            assert type_background[key] == badge_background[key], key
        badge_name = f"contentSourceBadge{index}"
        assert (await app.get(badge_name, props="labelShown"))["labelShown"] is False
        assert (await app.get(badge_name, props="highlighted"))["highlighted"] is True
        await asyncio.sleep(1)
        await app.screenshot(save_to=tmp_path / "badges_card_hover.png")
        type_badge = f"typeBadge{index}"
        await _hover_until(app, type_badge, "labelShown", True)
        assert (await app.get(type_badge, props="label"))["label"] == "QML widget"
        assert (await app.get(badge_name, props="labelShown"))["labelShown"] is False
        await asyncio.sleep(0.5)
        await app.screenshot(save_to=tmp_path / "badges_type_hover.png")
        await _hover_until(app, badge_name, "labelShown", True)
        await app.wait(type_badge, property="labelShown", value=False, timeout=3000)
        await asyncio.sleep(0.5)
        await app.screenshot(save_to=tmp_path / "badges_badge_hover.png")
        await app.hover("Installed")
        await app.wait(f"typeBadge{index}Background", property="opacity", value=0, timeout=3000)
        assert (await app.get(f"typeBadge{index}Icon", props="opacity"))["opacity"] == pytest.approx(0.25, abs=0.01)
        assert (await app.get(f"contentSourceBadge{index}Icon", props="opacity"))["opacity"] == pytest.approx(0.25, abs=0.01)
        assert (await app.get(badge_name, props="labelShown"))["labelShown"] is False
        assert (await app.get(badge_name, props="highlighted"))["highlighted"] is False
        await asyncio.sleep(1)
        await app.screenshot(save_to=tmp_path / "badges_no_hover.png")
        print("screenshots:", tmp_path)


async def _hover_until(app: ChuckClient, item: str, prop: str, value: object) -> None:
    """Hover item until prop has value. A synthetic mouse move is sometimes
    delivered while the card still scales up, and the hover is missed."""
    for attempt in range(3):
        await app.hover(item)
        try:
            await app.wait(item, property=prop, value=value, timeout=1500)
            return
        except ChuckError:
            if attempt == 2:
                raise


@pytest.mark.asyncio
async def test_sort_dropdown_shows_or_hides_each_content_folder(user_content_harness: tuple[int, Path], tmp_path: Path) -> None:
    port, content_dir = user_content_harness
    _add_item(content_dir.parent / "workshop", WORKSHOP_ID, WORKSHOP_ID)
    _add_item(content_dir, "own_item", None)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, "own_item")
        await app.keys(key="Escape")

        async def shown(folder: str) -> bool:
            return await find_index(app, lambda p: str(p["absoluteStoragePath"]).endswith("/" + folder)) is not None

        async def has_example() -> bool:
            return await find_index(app, lambda p: p["exampleContent"] != 0) is not None

        async def toggle(name: str) -> None:
            await app.click("installedSortMode")
            await asyncio.sleep(0.3)
            await app.click(name)
            await app.keys(key="Escape")
            await asyncio.sleep(1.5)

        assert await shown(WORKSHOP_ID) and await shown("own_item") and await has_example()

        await toggle("installedShowSteamContent")
        assert not await shown(WORKSHOP_ID)
        assert await shown("own_item")
        await toggle("installedShowUserContent")
        assert not await shown("own_item")
        await toggle("installedShowExampleContent")
        assert not await has_example()

        await app.click("installedSortMode")
        await asyncio.sleep(0.3)
        await app.screenshot(save_to=tmp_path / "sort_dropdown_sources.png")
        for name in ("installedShowSteamContent", "installedShowUserContent", "installedShowExampleContent"):
            await app.click(name)
        await app.keys(key="Escape")
        await asyncio.sleep(1.5)
        assert await shown(WORKSHOP_ID) and await shown("own_item") and await has_example()
        print("screenshot:", tmp_path / "sort_dropdown_sources.png")


@pytest.mark.asyncio
async def test_steam_download_cannot_be_edited_only_removed(user_content_harness: tuple[int, Path]) -> None:
    port, content_dir = user_content_harness
    _add_item(content_dir.parent / "workshop", WORKSHOP_ID, WORKSHOP_ID)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, WORKSHOP_ID)
        edit = await app.get("editContent", props="enabled,text")
        assert edit["enabled"] is False
        assert edit["text"] == "Can't edit Workshop downloads"
        remove = await app.get("removeItem", props="enabled,text")
        assert remove["enabled"] is True
        assert remove["text"] == "Unsubscribe and Remove"
        assert (await app.get("openWorkshopPage", props="visible"))["visible"] is True


def _app_log_mentions(text: str, since: float) -> bool:
    log_dir = Path(os.environ.get("TEMP", "")) / "ScreenPlay" / "Logs"
    return any(
        text in log.read_text(encoding="utf-8", errors="replace")
        for log in log_dir.glob("*-ScreenPlay-*.log")
        if log.stat().st_mtime >= since
    )


@pytest.mark.asyncio
async def test_remove_steam_download(user_content_harness: tuple[int, Path], tmp_path: Path) -> None:
    """An older download: no workshopid in its project.json, and a subfolder.
    --isolated-appdata disables SteamUtil, so this never reaches the real account."""
    port, content_dir = user_content_harness
    started = time.time() - 2
    folder = _add_item(content_dir.parent / "workshop", WORKSHOP_ID, None)
    project_path = folder / "project.json"
    project = json.loads(project_path.read_text(encoding="utf-8"))
    project["title"] = "apocolyptic nature 1080p 60fps " * 8
    project_path.write_text(json.dumps(project), encoding="utf-8")
    (folder / "assets").mkdir()
    (folder / "assets" / "image.txt").write_text("x", encoding="utf-8")
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, WORKSHOP_ID)
        await app.click("removeItem")
        await app.wait("deleteDialog", property="visible", value=True, timeout=5000)
        confirm = await app.get("removeContentConfirm", props="text")
        assert confirm["text"] == "Unsubscribe and Remove"
        assert (await app.get("removeContentHeadline", props="truncated"))["truncated"] is True
        # Focus moves to Cancel once the open animation has finished.
        await app.wait("removeContentCancel", property="activeFocus", value=True, timeout=3000)
        await asyncio.sleep(0.5)
        await app.screenshot(save_to=tmp_path / "remove_dialog.png")
        await app.click("removeContentConfirm")

        for _ in range(40):
            if not folder.exists():
                break
            await asyncio.sleep(0.25)
        assert not folder.exists()
        assert _app_log_mentions(f"Disabled, not unsubscribing from QVariant(QString, \"{WORKSHOP_ID}\")", started)


@pytest.mark.asyncio
async def test_cancel_keeps_the_item(user_content_harness: tuple[int, Path], tmp_path: Path) -> None:
    port, content_dir = user_content_harness
    folder = _add_item(content_dir, "2026_11_04_163000", None)
    async with ChuckClient(port=port) as app:
        await _reload_and_open_menu(app, "2026_11_04_163000")
        await app.click("removeItem")
        await app.wait("deleteDialog", property="visible", value=True, timeout=5000)
        assert (await app.get("removeContentConfirm", props="text"))["text"] == "Remove"
        await asyncio.sleep(0.5)
        await app.screenshot(save_to=tmp_path / "remove_dialog_own.png")
        await app.click("removeContentCancel")
        await app.wait("deleteDialog", property="visible", value=False, timeout=5000)
        await asyncio.sleep(1.5)
        assert folder.exists()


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
