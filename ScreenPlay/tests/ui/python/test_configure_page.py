# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The Configure page: its Wallpaper and Widgets tabs, the widget minimap and
per-widget settings.

A changed setting is checked in the widget's own process (its own tester
server), and in the sandboxed profiles.json it is saved to.
"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_QML_AURORA,
    EXAMPLE_WIDGET_ANALOG_CLOCK,
    EXAMPLE_WIDGET_DIGITAL_CLOCK,
    EXAMPLE_WIDGET_HELLO_WORLD,
    EXAMPLE_WIDGET_WEATHER,
    MANAGER,
    child_client,
    find_index_by_example,
    open_example_drawer,
    sandbox_profile_path,
    widget_tester_port,
)

CLOCK_FOLDER = "widget_digital_clock"
WORLD_CLOCK_FOLDER = "widget_analog_clock"
WEATHER_FOLDER = "widget_weather"


async def _open_configure(app: ChuckClient, tab: str) -> None:
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.click("ContentSettings")
    await app.wait("contentSettingsView", property="visible", value=True, timeout=5000)
    # A click during the page transition lands on the moving page.
    await app.wait("stackView", property="busy", value=False, timeout=5000)
    await app.click(tab)
    await app.wait(tab, property="checked", value=True, timeout=3000)


async def _start_clock(app: ChuckClient) -> None:
    await _start_example(app, EXAMPLE_WIDGET_DIGITAL_CLOCK)


async def _start_example(app: ChuckClient, example: int) -> None:
    running = (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"]
    index = await find_index_by_example(app, example)
    if index is None:
        pytest.skip("example widget not present (is example content shipped/enabled?)")
    item = f"installedItem{index}"
    # Start only shows while the item is hovered.
    for _ in range(25):
        await app.hover(item)
        try:
            await app.click("btnStartWidget", root=item)
            break
        except Exception:
            await asyncio.sleep(0.2)
    else:
        pytest.fail(f"Start button of {item} never became clickable")
    await app.wait(MANAGER, property="activeWidgetsCounter", value=running + 1, timeout=20000)
    # Starting a widget enters edit mode; leave it so the widget is saved.
    await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
    await app.click("miWidgetsEditMode")
    await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)


def _saved_clock_setting(name: str):
    profile = sandbox_profile_path()
    if profile is None:
        pytest.skip("isolated appdata path is only known on Windows")
    data = json.loads(profile.read_text(encoding="utf-8"))
    for p in data["profiles"]:
        for widget in p.get("widgets", []):
            if Path(widget["absolutePath"]).name == CLOCK_FOLDER:
                return widget["properties"]["Clock"][name]["value"]
    return None


@pytest.mark.asyncio
async def test_widgets_tab_empty_state_links_to_installed(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_configure(app, "contentSettingsTabWidgets")
        await app.wait("widgetsEmptyState", property="visible", value=True, timeout=5000)
        await app.screenshot(save_to=tmp_path / "configure_widgets_empty.png")
        print(f"screenshot: {tmp_path / 'configure_widgets_empty.png'}")

        await app.click("widgetsBrowse")
        await app.wait("gridView", property="visible", value=True, timeout=5000)
        # Lands on Installed with the widget filter, not on All.
        await app.wait("installedTabWidgets", property="checked", value=True, timeout=5000)


@pytest.mark.asyncio
async def test_wallpaper_tab_opens(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await _open_configure(app, "contentSettingsTabWallpaper")
        await app.wait("wallpaperSettingsPage", property="visible", value=True, timeout=5000)
        await asyncio.sleep(0.5)
        await app.screenshot(save_to=tmp_path / "configure_wallpaper.png")
        print(f"screenshot: {tmp_path / 'configure_wallpaper.png'}")


@pytest.mark.asyncio
async def test_project_fps_limit_caps_inherited_fps(harness_port: int) -> None:
    """Aurora's project.json sets an "fpsLimit". With the global limit left at
    unlimited, the wallpaper's inherited FPS is that cap."""
    project = Path(__file__).resolve().parents[4] / "Content" / "wallpaper_qml_aurora" / "project.json"
    fps_limit = json.loads(project.read_text(encoding="utf-8"))["fpsLimit"]
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await open_example_drawer(app, EXAMPLE_QML_AURORA)
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)

            await _open_configure(app, "contentSettingsTabWallpaper")
            await app.wait("wallpaperFpsLimitComboBox", property="currentValue", value=fps_limit, timeout=5000)
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)


@pytest.mark.asyncio
async def test_monitor_keeps_its_size_on_timeline_click(harness_port: int, tmp_path: Path) -> None:
    """The monitor preview was scaled once while the page was still being laid
    out, so it came up too small and only grew to its real size after a click
    on a timeline section."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await open_example_drawer(app, EXAMPLE_QML_AURORA)
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=5000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)

            await _open_configure(app, "contentSettingsTabWallpaper")
            await app.wait("settingsTimelineSelect0", timeout=5000)
            await asyncio.sleep(0.5)
            before = await app.get("settingsMonitorSelection/monitorItem0", props="width,height")
            await app.screenshot(save_to=tmp_path / "monitor_before_click.png")

            await app.click("settingsTimelineSelect0")
            await asyncio.sleep(0.5)
            after = await app.get("settingsMonitorSelection/monitorItem0", props="x,y,width,height")
            await app.screenshot(save_to=tmp_path / "monitor_after_click.png")
            assert (after["width"], after["height"]) == pytest.approx((before["width"], before["height"]), abs=1)

            # Scaled to fit: with one monitor, one side fills the box up to
            # its 10 px margins.
            single_monitor = not await app.find(root="settingsMonitorSelection", props={"objectName": "monitorItem1"})
            box = await app.get("settingsMonitorSelection", props="width,height")
            assert not single_monitor or max(after["width"] / (box["width"] - 20), after["height"] / (box["height"] - 20)) == pytest.approx(1, abs=0.02)
            if single_monitor:
                assert after["x"] + after["width"] / 2 == pytest.approx(box["width"] / 2, abs=1)
                assert after["y"] + after["height"] / 2 == pytest.approx(box["height"] / 2, abs=1)
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)


@pytest.mark.asyncio
async def test_minimap_shows_the_running_wallpaper(harness_port: int, tmp_path: Path) -> None:
    """The widget minimap showed the wallpaper of the timeline section last
    selected on the Wallpaper tab, not the one running behind the widgets."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", timeout=10000)
        try:
            await _start_clock(app)
            await open_example_drawer(app, EXAMPLE_QML_AURORA)
            await app.click("drawerTimelineBtnReset")
            await app.wait("drawerTimelineRoot", property="length", value=1, timeout=10000)
            await app.click("drawerTimelineSelect0")
            await app.click("monitorItem0")
            await app.click("btnLaunchContent")
            await app.wait("miCloseAll", property="enabled", value=True, timeout=20000)
            await app.click("drawerTimelineAddArea")
            await app.wait("drawerTimelineRoot", property="length", value=2, timeout=5000)

            running = [w for w in (await app.get(MANAGER, props="runningWallpapers"))["runningWallpapers"] if w["sectionState"] == "Active"]
            assert running, "Aurora is not running"
            aurora = Path(running[0]["absolutePath"]).name
            active = (await app.get(MANAGER, props="activeTimelineIndex"))["activeTimelineIndex"]

            await _open_configure(app, "contentSettingsTabWallpaper")
            await app.click(f"settingsTimelineSelect{1 - active}")
            await app.wait(MANAGER, property="selectedTimelineIndex", value=1 - active, timeout=5000)

            await app.click("contentSettingsTabWidgets")
            await app.wait("contentSettingsTabWidgets", property="checked", value=True, timeout=3000)
            await asyncio.sleep(0.5)
            await app.screenshot(save_to=tmp_path / "minimap.png")
            source = (await app.get("minimapMonitorWallpaper0", props="source"))["source"]
            assert aurora in source, source
        finally:
            if (await app.get("miCloseAll", props="enabled"))["enabled"]:
                await app.click("miCloseAll")
            await app.wait("miCloseAll", property="enabled", value=False, timeout=20000)


@pytest.mark.asyncio
async def test_timeline_follows_split_width(harness_port: int, tmp_path: Path) -> None:
    """Dragging the split handle resizes the timeline; its section lines must
    follow. They were assigned once and kept their old width."""
    async with ChuckClient(port=harness_port) as app:
        await _open_configure(app, "contentSettingsTabWallpaper")
        await app.wait("settingsTimelineIndicator0", timeout=5000)
        before_timeline = (await app.get("settingsTimelineRoot", props="width"))["width"]
        before_line = (await app.get("settingsTimelineIndicator0", props="width"))["width"]

        await app.drag("wallpaperSettingsSplitHandle", by=(-300, 0), steps=10)
        await asyncio.sleep(0.3)

        after_timeline = (await app.get("settingsTimelineRoot", props="width"))["width"]
        after_line = (await app.get("settingsTimelineIndicator0", props="width"))["width"]
        await app.screenshot(save_to=tmp_path / "configure_wallpaper_resized.png")
        assert after_timeline < before_timeline - 200
        assert after_line - before_line == pytest.approx(after_timeline - before_timeline, abs=2)


@pytest.mark.asyncio
async def test_widget_setting_reaches_widget_and_is_saved(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_clock(app)
            await _open_configure(app, "contentSettingsTabWidgets")
            await app.wait("widgetMarker0", property="visible", value=True, timeout=5000)
            await app.wait("widgetDetailsTitle", property="text", value="Digital Clock", timeout=5000)
            await app.wait("settingCheckbox_showSeconds", property="checked", value=True, timeout=5000)
            # Let the widget report its size so the map draws it to scale.
            await asyncio.sleep(1.5)
            await app.screenshot(save_to=tmp_path / "configure_widgets.png")
            print(f"screenshot: {tmp_path / 'configure_widgets.png'}")

            port = await widget_tester_port(app, CLOCK_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("clockSeconds", property="visible", value=True, timeout=5000)

                await app.click("settingCheckbox_showSeconds")
                await widget.wait("clockSeconds", property="visible", value=False, timeout=5000)
                await app.click("settingCheckbox_showDate")
                await widget.wait("clockDate", property="visible", value=False, timeout=5000)

            for _ in range(40):
                if _saved_clock_setting("showSeconds") is False:
                    break
                await asyncio.sleep(0.25)
            assert _saved_clock_setting("showSeconds") is False
            assert _saved_clock_setting("showDate") is False

            await app.click("widgetDetailsClose")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
            await app.wait("widgetsEmptyState", property="visible", value=True, timeout=5000)
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_saved_widget_setting_survives_restart(harness_port: int) -> None:
    """A widget started with saved settings gets them before it shows."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_clock(app)
            await _open_configure(app, "contentSettingsTabWidgets")
            await app.wait("settingCheckbox_twelveHour", property="checked", value=False, timeout=5000)
            await app.click("settingCheckbox_twelveHour")
            for _ in range(40):
                if _saved_clock_setting("twelveHour") is True:
                    break
                await asyncio.sleep(0.25)
            assert _saved_clock_setting("twelveHour") is True

            # Restarting the process replays the saved settings on connect.
            await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
            profile = json.loads(sandbox_profile_path().read_text(encoding="utf-8"))
            clock = next(
                w for p in profile["profiles"] for w in p.get("widgets", []) if Path(w["absolutePath"]).name == CLOCK_FOLDER
            )
            assert await app.invoke(
                MANAGER, "startWidget", clock["absolutePath"], {"x": clock["positionX"], "y": clock["positionY"]}, clock["properties"], False
            )
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, CLOCK_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                text = (await widget.get("clockSeconds", props="text"))["text"]
                assert text.endswith(("AM", "PM")), text
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


def _saved_setting(folder: str, category: str, name: str):
    profile = sandbox_profile_path()
    if profile is None:
        pytest.skip("isolated appdata path is only known on Windows")
    data = json.loads(profile.read_text(encoding="utf-8"))
    for p in data["profiles"]:
        for widget in p.get("widgets", []):
            if Path(widget["absolutePath"]).name == folder:
                return widget["properties"][category][name]["value"]
    return None


@pytest.mark.asyncio
async def test_list_setting_adds_and_removes_entries(harness_port: int, tmp_path: Path) -> None:
    """The World Clock's time zones: a match picked from the suggestions is
    added, a removed entry goes away, and both reach the widget and
    profiles.json."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_example(app, EXAMPLE_WIDGET_ANALOG_CLOCK)
            await _open_configure(app, "contentSettingsTabWidgets")
            await app.wait("widgetDetailsTitle", property="text", value="World Clock", timeout=5000)
            await app.wait("settingListRemove_timeZones_6", property="visible", value=True, timeout=5000)

            port = await widget_tester_port(app, WORLD_CLOCK_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("clockView", property="count", value=7, timeout=5000)

                # Not a zone id, but its only match is.
                await app.click("settingListInput_timeZones")
                await app.keys("settingListInput_timeZones", text="paris")
                await app.keys("settingListInput_timeZones", key="Return")
                await widget.wait("clockView", property="count", value=8, timeout=5000)
                await app.screenshot(save_to=tmp_path / "configure_list_setting.png")
                print(f"screenshot: {tmp_path / 'configure_list_setting.png'}")

                await app.click("settingListRemove_timeZones_0")
                await widget.wait("clockView", property="count", value=7, timeout=5000)

            for _ in range(40):
                zones = _saved_setting(WORLD_CLOCK_FOLDER, "Clock", "timeZones")
                if zones and "Europe/Paris" in zones and "America/Los_Angeles" not in zones:
                    break
                await asyncio.sleep(0.25)
            zones = _saved_setting(WORLD_CLOCK_FOLDER, "Clock", "timeZones")
            assert zones is not None and zones[-1] == "Europe/Paris" and "America/Los_Angeles" not in zones, zones
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_saved_settings_follow_project_json(harness_port: int) -> None:
    """A widget saved before its project.json gained a setting option still
    gets it: here the time zone suggestions, which an old profile lacks. Only
    the saved value is taken over."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            index = await find_index_by_example(app, EXAMPLE_WIDGET_ANALOG_CLOCK)
            if index is None:
                pytest.skip("example widget not present (is example content shipped/enabled?)")
            path = (await app.get(f"installedItem{index}", props="absoluteStoragePath"))["absoluteStoragePath"]
            saved = {"Clock": {"timeZones": {"type": "list", "text": "Time zones", "value": ["Europe/Berlin"]}}}
            assert await app.invoke(MANAGER, "startWidget", path, {"x": 0, "y": 0}, saved, False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, WORLD_CLOCK_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("clockView", property="count", value=1, timeout=5000)

                await _open_configure(app, "contentSettingsTabWidgets")
                await app.wait("widgetDetailsTitle", property="text", value="World Clock", timeout=5000)
                await app.click("settingListInput_timeZones")
                await app.keys("settingListInput_timeZones", text="paris")
                await app.keys("settingListInput_timeZones", key="Return")
                await widget.wait("clockView", property="count", value=2, timeout=5000)
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_text_setting_reaches_widget(harness_port: int) -> None:
    """The Weather city typed on the Configure page shows in the widget."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_example(app, EXAMPLE_WIDGET_WEATHER)
            await _open_configure(app, "contentSettingsTabWidgets")
            await app.wait("widgetDetailsTitle", property="text", value="Weather", timeout=5000)

            port = await widget_tester_port(app, WEATHER_FOLDER)
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                await widget.wait("weatherNoCity", property="visible", value=True, timeout=5000)

                await app.click("settingText_city")
                await app.keys("settingText_city", text="Oslo")
                await app.keys("settingText_city", key="Return")
                await widget.wait("weatherCity", property="text", value="Oslo", timeout=5000)
                await widget.wait("weatherNoCity", property="visible", value=False, timeout=5000)

            for _ in range(40):
                if _saved_setting(WEATHER_FOLDER, "Weather", "city") == "Oslo":
                    break
                await asyncio.sleep(0.25)
            assert _saved_setting(WEATHER_FOLDER, "Weather", "city") == "Oslo"
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_close_all_asks_first(harness_port: int, tmp_path: Path) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_clock(app)
            await _open_configure(app, "contentSettingsTabWidgets")
            await app.click("widgetsCloseAll")
            await app.wait("widgetsCloseAllDialog", property="opened", value=True, timeout=3000)
            await app.screenshot(save_to=tmp_path / "close_all_dialog.png")
            print(f"screenshot: {tmp_path / 'close_all_dialog.png'}")
            await app.click("widgetsCloseAllCancel")
            await app.wait("widgetsCloseAllDialog", property="visible", value=False, timeout=3000)
            assert (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] == 1

            await app.click("widgetsCloseAll")
            await app.wait("widgetsCloseAllDialog", property="opened", value=True, timeout=3000)
            await app.click("widgetsCloseAllConfirm")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_new_widgets_do_not_overlap(harness_port: int) -> None:
    """Widgets started one after another get their own cell along the right
    edge instead of all landing at 0, 0."""
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_clock(app)
            await _start_example(app, EXAMPLE_WIDGET_HELLO_WORLD)
            widgets = (await app.get(MANAGER, props="runningWidgets"))["runningWidgets"]
            assert len(widgets) == 2, widgets
            first, second = ((w["positionX"], w["positionY"]) for w in widgets)
            assert first != (0, 0) and second != (0, 0), widgets
            assert first != second, widgets
            # Same column, the second one below the first.
            assert first[0] == second[0] and second[1] > first[1], widgets
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.invoke(MANAGER, "removeAllRunningWidgets", False)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
