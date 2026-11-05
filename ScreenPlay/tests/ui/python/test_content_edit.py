# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Installed ▸ context menu ▸ Edit project settings: edit a user item's project.json.

Covers TESTS.md 1.19–1.21, 1.28–1.31 and 1.35–1.37. The entry is only offered for the user's own content:
shipped examples are read-only and Workshop items are rewritten by Steam. The
editing tests never touch Content/: they run the app against a temporary user
content folder (user_content_harness) and edit a fresh copy of an example
widget placed there. A new preview is set through the image selector with a
file from disk; grabbing a frame from the running item is not covered, it is
visual-only.
"""
from __future__ import annotations

import asyncio
import hashlib
import json
import shutil
import struct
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
OTHER_FOLDER = "uitest_other_widget"
# Larger than a thumbnail and a different picture from SOURCE_WIDGET's preview.
NEW_PREVIEW = SOURCE_WIDGET.parent / "wallpaper_qml_aurora" / "preview.jpg"
# ShaderEffect.Compiled
SHADER_EFFECT_COMPILED = 0


def _copy_widget(content_dir: Path, folder: str = COPY_FOLDER) -> Path:
    dest = content_dir / folder
    # shutil.copy (not copy2) gives fresh mtimes, so the copy sorts to the top
    # of the install-date-desc grid where its delegate is instantiated.
    shutil.copytree(SOURCE_WIDGET, dest, copy_function=shutil.copy)
    return dest


def _digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _use_thumbnail(copy: Path, name: str) -> None:
    project_path = copy / "project.json"
    project = json.loads(project_path.read_text(encoding="utf-8"))
    project["previewThumbnail"] = name
    project_path.write_text(json.dumps(project), encoding="utf-8")


def _png_size(path: Path) -> tuple[int, int]:
    return struct.unpack(">II", path.read_bytes()[16:24])


def _jpeg_size(path: Path) -> tuple[int, int]:
    data = path.read_bytes()
    assert data[:2] == b"\xff\xd8", "not a JPEG"
    pos = 2
    while True:
        marker = data[pos + 1]
        length = struct.unpack(">H", data[pos + 2 : pos + 4])[0]
        if 0xC0 <= marker <= 0xC2:
            height, width = struct.unpack(">HH", data[pos + 5 : pos + 9])
            return width, height
        pos += 2 + length


async def _preview_source(app: ChuckClient, folder: str) -> str | None:
    index = await find_index(
        app, lambda p: p["absoluteStoragePath"].rstrip("/").endswith("/" + folder)
    )
    if index is None:
        return None
    return (await app.get(f"installedItem{index}", props="primaryImageSource"))["primaryImageSource"]


async def _save_new_preview(app: ChuckClient, index: int) -> None:
    await _open_edit_popup(app, index)
    await app.set("contentEditImageSelector", "imageSource", NEW_PREVIEW.as_uri())
    await app.click("contentEditSave")
    await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)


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
    """Edit project settings ▸ new title ▸ Save writes project.json and the grid shows it."""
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
    """Edit project settings ▸ new title ▸ Cancel leaves project.json and preview.png as they were."""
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


@pytest.mark.asyncio
async def test_new_preview_updates_thumbnail_of_that_item_only(
    user_content_harness: tuple[int, Path],
) -> None:
    """The grid shows previewThumbnail, so a new preview has to replace it too.

    The list reloads after a save, and only the edited item may get a new image
    URL. Every other item keeps its URL, and with it the cached image.
    """
    port, content_dir = user_content_harness
    other = _copy_widget(content_dir, OTHER_FOLDER)
    copy = _copy_widget(content_dir)
    for item in (copy, other):
        shutil.copy(item / "preview.png", item / "previewThumbnail.jpg")
        _use_thumbnail(item, "previewThumbnail.jpg")
    thumbnail_before = _digest(copy / "previewThumbnail.jpg")
    other_thumbnail_before = _digest(other / "previewThumbnail.jpg")

    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        source_before = await _preview_source(app, COPY_FOLDER)
        other_source_before = await _preview_source(app, OTHER_FOLDER)
        index = await _reload_and_find_copy(app)

        await _save_new_preview(app, index)

        assert _png_size(copy / "preview.png") == _jpeg_size(NEW_PREVIEW)
        assert _digest(copy / "previewThumbnail.jpg") != thumbnail_before
        assert _jpeg_size(copy / "previewThumbnail.jpg") == (320, 180)
        assert _digest(other / "previewThumbnail.jpg") == other_thumbnail_before

        for _ in range(30):
            await asyncio.sleep(0.2)
            source_after = await _preview_source(app, COPY_FOLDER)
            if source_after is not None and source_after != source_before:
                break
        else:
            pytest.fail("the edited item kept its old image URL")
        assert source_after.split("#")[0] == source_before.split("#")[0]
        assert await _preview_source(app, OTHER_FOLDER) == other_source_before


@pytest.mark.asyncio
async def test_new_preview_keeps_shared_thumbnail_full_size(
    user_content_harness: tuple[int, Path],
) -> None:
    """Older projects name one file as both; it must not shrink to a thumbnail."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    _use_thumbnail(copy, "preview.png")
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _save_new_preview(app, index)
    assert _png_size(copy / "preview.png") == _jpeg_size(NEW_PREVIEW)


@pytest.mark.asyncio
async def test_new_preview_stays_inside_content_folder(
    user_content_harness: tuple[int, Path],
) -> None:
    """project.json can come from the Workshop, so its paths are not trusted."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    outside = content_dir / "outside.jpg"
    outside.write_bytes(b"untouched")
    _use_thumbnail(copy, "../outside.jpg")
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _save_new_preview(app, index)
    assert outside.read_bytes() == b"untouched"
    assert _jpeg_size(copy / "outside.jpg") == (320, 180)


def _set_properties(copy: Path, properties: dict, project_type: str | None = None) -> None:
    project_path = copy / "project.json"
    project = json.loads(project_path.read_text(encoding="utf-8"))
    project["properties"] = properties
    if project_type:
        project["type"] = project_type
    project_path.write_text(json.dumps(project), encoding="utf-8")


def _properties(copy: Path) -> dict:
    return json.loads((copy / "project.json").read_text(encoding="utf-8"))["properties"]


async def _open_settings_tab(app: ChuckClient) -> None:
    index = await _reload_and_find_copy(app)
    await _open_edit_popup(app, index)
    await app.click("contentEditTabSettings")
    await app.wait("contentEditSettings", property="visible", value=True, timeout=5000)


async def _replace_text(app: ChuckClient, name: str, text: str) -> None:
    await app.click(name)
    await app.keys(name, shortcut="Ctrl+A")
    await app.keys(name, text=text)


async def _save_and_close(app: ChuckClient) -> None:
    await app.click("contentEditSave")
    await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)


@pytest.mark.asyncio
async def test_popup_height_is_constant(user_content_harness: tuple[int, Path]) -> None:
    """The popup keeps its height on both tabs, however many settings an item has."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    many = {f"setting{i}": {"type": "bool", "value": True} for i in range(40)}
    async with ChuckClient(port=port) as app:
        heights = set()
        for settings in ({"Group": {"only": {"type": "bool", "value": True}}}, {"Group": many}):
            _set_properties(copy, settings)
            await _open_settings_tab(app)
            heights.add((await app.get("contentEditPopup", props="height"))["height"])
            await app.click("contentEditTabDetails")
            await app.wait("contentEditTitle", property="visible", value=True, timeout=5000)
            heights.add((await app.get("contentEditPopup", props="height"))["height"])
            await app.click("contentEditCancel")
            await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)
        assert len(heights) == 1


@pytest.mark.asyncio
async def test_settings_list_makes_room_for_scroll_bar(user_content_harness: tuple[int, Path]) -> None:
    """The bar is always there and the rows end where it starts, so it covers no add button."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    _set_properties(copy, {"Group": {"only": {"type": "bool", "value": True}}})
    async with ChuckClient(port=port) as app:
        await _open_settings_tab(app)
        bar = await app.get("editSettingsScrollBar", props="visible,width")
        assert bar["visible"] is True
        row = (await app.get("editSettingGroup_0", props="width"))["width"]
        list_width = (await app.get("editSettingsList", props="width"))["width"]
        assert row + bar["width"] <= list_width
        await app.click("contentEditCancel")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)


@pytest.mark.asyncio
async def test_preview_compiles_plain_shaders(user_content_harness: tuple[int, Path]) -> None:
    """The live preview shows content written with plain .frag shaders."""
    port, content_dir = user_content_harness
    shutil.copytree(SOURCE_WIDGET.parent / "wallpaper_qml_aurora", content_dir / COPY_FOLDER, copy_function=shutil.copy)
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _open_edit_popup(app, index)
        await app.wait("auroraSky", property="status", value=SHADER_EFFECT_COMPILED, timeout=15000)
        await app.click("contentEditCancel")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)


@pytest.mark.asyncio
async def test_popup_disables_items_behind_it(user_content_harness: tuple[int, Path]) -> None:
    """Installed items don't react while the popup is open, and do again after."""
    port, content_dir = user_content_harness
    _copy_widget(content_dir)
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _open_edit_popup(app, index)
        assert (await app.get("gridView", props="enabled"))["enabled"] is False
        await app.click("contentEditCancel")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)
        assert (await app.get("gridView", props="enabled"))["enabled"] is True


@pytest.mark.asyncio
async def test_settings_edit_ranges_and_keep_unknown_fields(
    user_content_harness: tuple[int, Path],
) -> None:
    """A changed range lands in project.json; fields ScreenPlay doesn't know stay."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    _set_properties(
        copy,
        {
            "Look": {
                "speed": {"type": "slider", "from": 0, "to": 10, "stepSize": 1, "value": 5, "custom": "kept"},
                "strange": {"type": "future", "value": 1},
            }
        },
    )
    async with ChuckClient(port=port) as app:
        await _open_settings_tab(app)
        # QJsonObject sorts keys, so speed comes before strange.
        await _replace_text(app, "editSettingTo", "20")
        await _replace_text(app, "editSettingStep", "0.5")
        await _replace_text(app, "editSettingValue", "12.5")
        await _save_and_close(app)

    assert _properties(copy) == {
        "Look": {
            "speed": {"type": "slider", "from": 0, "to": 20, "stepSize": 0.5, "value": 12.5, "custom": "kept"},
            "strange": {"type": "future", "value": 1},
        }
    }


@pytest.mark.asyncio
async def test_settings_add_every_type(user_content_harness: tuple[int, Path]) -> None:
    """Add group, then one setting of each type, written with that type's fields."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    _set_properties(copy, {})
    types = ["slider", "bool", "color", "file", "text", "list", "account"]
    async with ChuckClient(port=port) as app:
        await _open_settings_tab(app)
        await app.wait("editSettingsEmpty", property="visible", value=True, timeout=5000)
        await app.click("editSettingGroupAdd")
        for index, name in enumerate(types):
            # A new setting gets selected, so the inspector shows it.
            if index > 0:
                await app.click("editSettingAdd_0")
            await _replace_text(app, "editSettingName", f"my{name.capitalize()}")
            await app.set("editSettingType", "currentIndex", index)
        await app.wait("editSettingService", property="visible", value=True, timeout=5000)
        await _save_and_close(app)

    assert _properties(copy) == {
        "Settings group": {
            "mySlider": {"type": "slider", "from": 0, "to": 100, "stepSize": 1, "value": 0},
            "myBool": {"type": "bool", "value": False},
            "myColor": {"type": "color", "value": "#ffffff"},
            "myFile": {"type": "file", "value": ""},
            "myText": {"type": "text", "value": ""},
            "myList": {"type": "list", "value": []},
            "myAccount": {"type": "account", "service": "twitch", "value": ""},
        }
    }


@pytest.mark.asyncio
async def test_settings_invalid_range_blocks_save(user_content_harness: tuple[int, Path]) -> None:
    """A range that can't work keeps the popup open and leaves project.json alone."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    original = {"Look": {"speed": {"type": "slider", "from": 0, "to": 10, "stepSize": 1, "value": 5}}}
    _set_properties(copy, original)
    async with ChuckClient(port=port) as app:
        await _open_settings_tab(app)
        await _replace_text(app, "editSettingFrom", "50")
        await app.wait("editSettingError", property="visible", value=True, timeout=5000)
        await app.click("contentEditSave")
        await asyncio.sleep(0.5)
        assert (await app.get("contentEditPopup", props="visible"))["visible"] is True
        assert _properties(copy) == original
        await app.click("contentEditCancel")
        await app.wait("contentEditPopup", property="visible", value=False, timeout=5000)
    assert _properties(copy) == original


@pytest.mark.asyncio
async def test_title_edit_leaves_handwritten_settings_alone(
    user_content_harness: tuple[int, Path],
) -> None:
    """Settings the editor would reject must not stop an unrelated save."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    original = {"Look": {"Bad Name": {"type": "slider", "from": 9, "to": 1, "value": 5}}}
    _set_properties(copy, original)
    async with ChuckClient(port=port) as app:
        index = await _reload_and_find_copy(app)
        await _open_edit_popup(app, index)
        await _replace_title(app, "New title")
        await _save_and_close(app)
    assert _properties(copy) == original


@pytest.mark.asyncio
async def test_godot_wallpaper_settings_are_editable(user_content_harness: tuple[int, Path]) -> None:
    """Godot wallpapers offer the entry too, and their settings can be changed."""
    port, content_dir = user_content_harness
    copy = _copy_widget(content_dir)
    # The grid only lists a Godot project that has this scene.
    (copy / "wallpaper.tscn").touch()
    _set_properties(
        copy,
        {"Cube": {"spinSpeed": {"type": "slider", "from": 0, "to": 3, "stepSize": 0.1, "value": 0.8}}},
        "godotWallpaper",
    )
    async with ChuckClient(port=port) as app:
        await _open_settings_tab(app)
        await _replace_text(app, "editSettingTo", "6")
        await _save_and_close(app)
    assert _properties(copy)["Cube"]["spinSpeed"]["to"] == 6
