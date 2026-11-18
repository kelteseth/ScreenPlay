# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Shipped example widgets start and load their QML without errors.

Each widget runs in its own SPWidget process with its own tester server
(helpers.widget_tester_port). The widget host only fades in once its content
Loader is Ready, so a widget whose main.qml fails to load never reaches
opacity 1. A screenshot of every widget is saved for review. Script errors
after loading do not stop the fade-in; those are caught from the widget's
log file where it is known for the platform.
"""
from __future__ import annotations

import asyncio
import os
import re
import sys
import time
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_ANALOG_CLOCK,
    EXAMPLE_WIDGET_AUDIO_BARS,
    EXAMPLE_WIDGET_AUDIO_SHADER,
    EXAMPLE_WIDGET_BAMBULAB,
    EXAMPLE_WIDGET_BATTERY,
    EXAMPLE_WIDGET_CALENDAR,
    EXAMPLE_WIDGET_CPU_CORES,
    EXAMPLE_WIDGET_DIGITAL_CLOCK,
    EXAMPLE_WIDGET_FRITZBOX_CALLS,
    EXAMPLE_WIDGET_FRITZBOX_PHONE,
    EXAMPLE_WIDGET_FRITZBOX_NETWORK,
    EXAMPLE_WIDGET_DISK_USAGE,
    EXAMPLE_WIDGET_GPU_USAGE,
    EXAMPLE_WIDGET_HELLO_WORLD,
    EXAMPLE_WIDGET_HOME_ASSISTANT,
    EXAMPLE_WIDGET_NETWORK_SPEED,
    EXAMPLE_WIDGET_NOW_PLAYING,
    EXAMPLE_WIDGET_RSS_GUARDIAN,
    EXAMPLE_WIDGET_RSS_HACKERNEWS,
    EXAMPLE_WIDGET_SUN_MOON,
    EXAMPLE_WIDGET_SYSTEM_STATS,
    EXAMPLE_WIDGET_TWITCH_ALERT,
    EXAMPLE_WIDGET_TWITCH_LIVE,
    EXAMPLE_WIDGET_WEATHER,
    EXAMPLE_WIDGET_WIFI,
    EXAMPLE_WIDGET_XKCD,
    EXAMPLE_WIDGET_YEAR_COUNTDOWN,
    MANAGER,
    child_client,
    find_index_by_example,
    set_widget_value,
    widget_tester_port,
)

_QML_ERROR = re.compile(
    r"\.qml:\d+.*(error|is not a type|is not installed|TypeError|ReferenceError|Cannot assign|Unable to assign|Cannot open)",
    re.IGNORECASE,
)


def _log_dir() -> Path | None:
    if sys.platform == "darwin":
        # Widget processes do not get --isolated-appdata, so they log to the
        # real cache dir.
        return Path.home() / "Library" / "Caches" / "ScreenPlay" / "Logs"
    temp = os.environ.get("TEMP") or os.environ.get("TMP")
    return Path(temp) / "ScreenPlay" / "Logs" if temp else None


def _widget_log_errors(since: float) -> list[str]:
    log_dir = _log_dir()
    if log_dir is None or not log_dir.is_dir():
        return []
    errors: list[str] = []
    # Widgets have no log file of their own, their output is in the manager's.
    for log in log_dir.glob("*-ScreenPlay-*.log"):
        if log.stat().st_mtime < since:
            continue
        for line in log.read_text(encoding="utf-8", errors="replace").splitlines():
            if _QML_ERROR.search(line):
                errors.append(f"{log.name}: {line}")
    return errors


async def _start_widget(app: ChuckClient, example: int) -> None:
    index = await find_index_by_example(app, example)
    if index is None:
        pytest.skip("example widget not present (is example content shipped/enabled?)")
    item = f"installedItem{index}"
    running = (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"]
    # Start is only enabled while the item is hovered, so hover before every
    # attempt instead of relying on where an earlier click left the pointer.
    for _ in range(25):
        await app.hover(item)
        try:
            await app.click("btnStartWidget", root=item)
            return
        except Exception:
            # A click can land and still report a failure; retrying then
            # would start a second instance.
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > running:
                return
            await asyncio.sleep(0.2)
    pytest.fail(f"Start button of {item} never became clickable")


@pytest.mark.asyncio
@pytest.mark.parametrize(
    ("example", "folder"),
    [
        pytest.param(EXAMPLE_WIDGET_ANALOG_CLOCK, "widget_analog_clock", id="analog_clock"),
        pytest.param(EXAMPLE_WIDGET_DIGITAL_CLOCK, "widget_digital_clock", id="digital_clock"),
        pytest.param(EXAMPLE_WIDGET_HELLO_WORLD, "widget_hello_world", id="hello_world"),
        pytest.param(EXAMPLE_WIDGET_RSS_GUARDIAN, "widget_rss_guardian", id="rss_guardian"),
        pytest.param(EXAMPLE_WIDGET_RSS_HACKERNEWS, "widget_rss_hackernews", id="rss_hackernews"),
        pytest.param(EXAMPLE_WIDGET_SYSTEM_STATS, "widget_system_stats", id="system_stats"),
        pytest.param(EXAMPLE_WIDGET_WEATHER, "widget_weather", id="weather"),
        pytest.param(EXAMPLE_WIDGET_XKCD, "widget_xkcd", id="xkcd"),
        pytest.param(EXAMPLE_WIDGET_YEAR_COUNTDOWN, "widget_year_countdown", id="year_countdown"),
        pytest.param(EXAMPLE_WIDGET_AUDIO_BARS, "widget_audio_bars", id="audio_bars"),
        pytest.param(EXAMPLE_WIDGET_AUDIO_SHADER, "widget_audio_shader", id="audio_shader"),
        pytest.param(EXAMPLE_WIDGET_CPU_CORES, "widget_cpu_cores", id="cpu_cores"),
        pytest.param(EXAMPLE_WIDGET_NETWORK_SPEED, "widget_network_speed", id="network_speed"),
        pytest.param(EXAMPLE_WIDGET_BATTERY, "widget_battery", id="battery"),
        pytest.param(EXAMPLE_WIDGET_DISK_USAGE, "widget_disk_usage", id="disk_usage"),
        pytest.param(EXAMPLE_WIDGET_CALENDAR, "widget_calendar", id="calendar"),
        pytest.param(EXAMPLE_WIDGET_SUN_MOON, "widget_sun_moon", id="sun_moon"),
        pytest.param(EXAMPLE_WIDGET_NOW_PLAYING, "widget_now_playing", id="now_playing"),
        pytest.param(EXAMPLE_WIDGET_WIFI, "widget_wifi", id="wifi"),
        pytest.param(EXAMPLE_WIDGET_TWITCH_LIVE, "widget_twitch_live", id="twitch_live"),
        pytest.param(EXAMPLE_WIDGET_TWITCH_ALERT, "widget_twitch_alert", id="twitch_alert"),
        pytest.param(EXAMPLE_WIDGET_HOME_ASSISTANT, "widget_home_assistant", id="home_assistant"),
        pytest.param(EXAMPLE_WIDGET_GPU_USAGE, "widget_gpu_usage", id="gpu_usage"),
        pytest.param(EXAMPLE_WIDGET_BAMBULAB, "widget_bambulab", id="bambulab"),
        pytest.param(EXAMPLE_WIDGET_FRITZBOX_NETWORK, "widget_fritzbox_network", id="fritzbox_network"),
        pytest.param(EXAMPLE_WIDGET_FRITZBOX_CALLS, "widget_fritzbox_calls", id="fritzbox_calls"),
        pytest.param(EXAMPLE_WIDGET_FRITZBOX_PHONE, "widget_fritzbox_phone", id="fritzbox_phone"),
    ],
)
async def test_example_widget_starts_cleanly(harness_port: int, tmp_path: Path, example: int, folder: str) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        started = time.time() - 1
        try:
            await _start_widget(app, example)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, folder)
            async with child_client(port) as widget:
                # Opacity 1 is only reached once main.qml loaded.
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                size = await widget.get("widgetRoot", props="width,height")
                assert size["width"] > 0 and size["height"] > 0, size
                # Let the widget run its first backend poll before the shot.
                await asyncio.sleep(3)
                shot = tmp_path / f"{folder}.png"
                await widget.screenshot(save_to=shot)
                print(f"widget screenshot: {shot}")
            assert (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] >= 1, (
                "widget process exited after starting"
            )
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)

        errors = _widget_log_errors(started)
        assert not errors, "widget logged QML errors:\n" + "\n".join(errors)


@pytest.mark.asyncio
async def test_twitch_alert_shows_and_dismisses(harness_port: int, tmp_path: Path) -> None:
    """A channel added in the widget's settings raises an alert card when it
    goes live, and the card goes away on dismiss or when the channel goes
    offline. wentLive is fired directly, so no channel has to actually go
    live."""
    login = "screenplay_alert_test"
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        try:
            await _start_widget(app, EXAMPLE_WIDGET_TWITCH_ALERT)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            port = await widget_tester_port(app, "widget_twitch_alert")
            async with child_client(port) as widget:
                await widget.wait("widgetRoot", property="opacity", value=1, timeout=20000)
                if not (await widget.get("twitchAlert", props="loggedIn"))["loggedIn"]:
                    pytest.skip("needs a Twitch login (log in once with a Twitch widget)")
                # A pasted link with capitals becomes the plain login.
                await set_widget_value(app, "widget_twitch_alert", "Twitch", "channels", [f"https://www.twitch.tv/{login.upper()}"])
                await widget.wait("twitchAlertChannel0", property="visible", value=True, timeout=5000)
                logins = (await widget.get("twitchAlert", props="logins"))["logins"]
                assert logins == [login], logins

                await widget.invoke("twitchAlertSource", "wentLive", login, "Alert Test", "Going live")
                await widget.wait("twitchAlertCard", property="visible", value=True, timeout=3000)
                name = await widget.get("twitchAlertName", props="text")
                assert name["text"] == "Alert Test", name
                # Mid-ripple, so the shot shows the rings.
                await asyncio.sleep(0.6)
                await widget.screenshot(save_to=tmp_path / "widget_twitch_alert_card.png")
                print(f"alert screenshot: {tmp_path / 'widget_twitch_alert_card.png'}")
                # The sound is loaded on the first alert, in its own file,
                # so a missing QtMultimedia shows up only here.
                await widget.wait("twitchAlertSoundEffect", property="status", value="Ready", timeout=5000)

                await widget.click("twitchAlertDismiss")
                await widget.wait("twitchAlertCard", property="visible", value=False, timeout=3000)

                await widget.invoke("twitchAlertSource", "wentLive", login, "Alert Test", "Going live")
                await widget.wait("twitchAlertCard", property="visible", value=True, timeout=3000)
                await widget.invoke("twitchAlertSource", "wentOffline", login)
                await widget.wait("twitchAlertCard", property="visible", value=False, timeout=3000)
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)
