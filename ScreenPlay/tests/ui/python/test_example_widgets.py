# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Shipped example widgets start and load their QML without errors.

Each widget runs in its own SPWidget process, out of chuck's reach, so the
test checks what the manager sees (the widget counted as running) and what
the widget process logged: a missing import, a type the module does not
export or a script error in main.qml all end up in its log file.
"""
from __future__ import annotations

import asyncio
import os
import re
import time
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_CALENDAR,
    EXAMPLE_WIDGET_DISK_USAGE,
    EXAMPLE_WIDGET_NOW_PLAYING,
    EXAMPLE_WIDGET_SUN_MOON,
    EXAMPLE_WIDGET_TWITCH_LIVE,
    EXAMPLE_WIDGET_WIFI,
    MANAGER,
    find_index_by_example,
)

_QML_ERROR = re.compile(
    r"main\.qml.*(error|is not a type|is not installed|TypeError|ReferenceError|Cannot assign|Unable to assign)",
    re.IGNORECASE,
)


def _log_dir() -> Path | None:
    temp = os.environ.get("TEMP") or os.environ.get("TMP")
    return Path(temp) / "ScreenPlay" / "Logs" if temp else None


def _widget_log_errors(since: float) -> list[str]:
    log_dir = _log_dir()
    if log_dir is None or not log_dir.is_dir():
        pytest.skip("widget log directory not found")
    errors: list[str] = []
    for log in log_dir.glob("*ScreenPlayWidget_*.log"):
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
    "example",
    [
        pytest.param(EXAMPLE_WIDGET_DISK_USAGE, id="disk_usage"),
        pytest.param(EXAMPLE_WIDGET_CALENDAR, id="calendar"),
        pytest.param(EXAMPLE_WIDGET_SUN_MOON, id="sun_moon"),
        pytest.param(EXAMPLE_WIDGET_NOW_PLAYING, id="now_playing"),
        pytest.param(EXAMPLE_WIDGET_WIFI, id="wifi"),
        pytest.param(EXAMPLE_WIDGET_TWITCH_LIVE, id="twitch_live"),
    ],
)
async def test_example_widget_starts_cleanly(harness_port: int, example: int) -> None:
    async with ChuckClient(port=harness_port) as app:
        await app.wait("gridView", property="visible", value=True, timeout=10000)
        started = time.time() - 1
        try:
            await _start_widget(app, example)
            await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
            # Let the widget load its QML and run its first backend poll.
            await asyncio.sleep(4)
            assert (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] >= 1, (
                "widget process exited right after starting"
            )
        finally:
            if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
                await app.click("miCloseAll")
            await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)

        errors = _widget_log_errors(started)
        assert not errors, "widget logged QML errors:\n" + "\n".join(errors)
