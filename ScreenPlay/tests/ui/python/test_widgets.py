# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Widgets: start from Installed, edit mode, persistence, close-all.

Covers TESTS.md 1.9 and 2.5. A widget runs in its own SPWidget process with
its own window; its drag bar and close button live there, out of reach of
chuck (which only drives the manager's QML window). Moving, resizing and
closing a single widget from its own chrome are therefore not tested here —
only the manager side: the counter, the edit-mode toggle and what lands in
the sandboxed profiles.json.
"""
from __future__ import annotations

import asyncio
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import (
    EXAMPLE_WIDGET_HELLO_WORLD,
    MANAGER,
    find_index_by_example,
    sandbox_profile_path,
)


def _profile_widget_paths() -> list[str]:
    profile = sandbox_profile_path()
    if profile is None:
        pytest.skip("isolated appdata path is only known on Windows")
    assert profile.is_file(), f"no sandboxed profiles.json at {profile}"
    data = json.loads(profile.read_text(encoding="utf-8"))
    return [w["absolutePath"] for p in data["profiles"] for w in p.get("widgets", [])]


async def _start_example_widget(app: ChuckClient, example: int) -> str:
    """Hover the widget's grid item and press its Start button. Returns the
    widget's storage folder name."""
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    index = await find_index_by_example(app, example)
    if index is None:
        pytest.skip("example widget not present (is example content shipped/enabled?)")
    item = f"installedItem{index}"
    folder = Path((await app.get(item, props="absoluteStoragePath"))["absoluteStoragePath"]).name
    # Start only shows while the item is hovered; clicking a widget item does
    # nothing else, but moves the pointer onto it.
    await app.click(item)
    # Fades in on hover; chuck's wait() takes no root, so poll the scoped click.
    for _ in range(25):
        try:
            await app.click("btnStartWidget", root=item)
            break
        except Exception:
            await asyncio.sleep(0.2)
    else:
        pytest.fail(f"Start button of {item} never became clickable")
    return folder


async def _start_and_finish(app: ChuckClient) -> str:
    """Start the hello-world example widget, check it enters edit mode, press
    Finish and check profiles.json lists it. Returns its folder name."""
    await app.wait("gridView", timeout=10000)
    state = await app.get(MANAGER, props="activeWidgetsCounter,widgetsEditMode")
    assert state["activeWidgetsCounter"] == 0
    assert not (await app.get("miWidgetsEditMode", props="enabled"))["enabled"]

    folder = await _start_example_widget(app, EXAMPLE_WIDGET_HELLO_WORLD)
    await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
    # Adding a widget drops the user straight into edit mode to place it.
    await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
    assert (await app.get("miWidgetsEditMode", props="checked"))["checked"]

    # "Finish" leaves edit mode and flushes the profile right away.
    await app.click("miWidgetsEditMode")
    await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)
    await asyncio.sleep(0.5)
    saved = _profile_widget_paths()
    assert any(Path(p).name == folder for p in saved), (
        f"widget {folder} missing from profiles.json after Finish: {saved}"
    )
    return folder


async def _close_all(app: ChuckClient) -> None:
    if (await app.get(MANAGER, props="activeWidgetsCounter"))["activeWidgetsCounter"] > 0:
        await app.click("miCloseAll")
    await app.wait(MANAGER, property="activeWidgetsCounter", value=0, timeout=20000)


@pytest.mark.asyncio
async def test_widget_start_edit_mode_and_close_all(harness_port: int) -> None:
    """Starting a widget enters edit mode; Finish leaves it and saves the
    widget to profiles.json; Close All while in edit mode stops the widget
    and cannot leave edit mode stuck on."""
    async with ChuckClient(port=harness_port) as app:
        try:
            await _start_and_finish(app)
            await app.click("miWidgetsEditMode")
            await app.wait(MANAGER, property="widgetsEditMode", value=True, timeout=5000)
        finally:
            await _close_all(app)

        # The edit-mode button is disabled without widgets, so edit mode must
        # not survive the last widget closing.
        await app.wait(MANAGER, property="widgetsEditMode", value=False, timeout=5000)
        assert not (await app.get("miWidgetsEditMode", props="enabled"))["enabled"]
        assert not (await app.get("miCloseAll", props="enabled"))["enabled"]


@pytest.mark.asyncio
async def test_close_all_removes_widget_from_profile(harness_port: int) -> None:
    """Close All clears widgets from profiles.json, the same as wallpapers, so
    they do not come back on the next start."""
    async with ChuckClient(port=harness_port) as app:
        try:
            folder = await _start_and_finish(app)
            assert any(Path(p).name == folder for p in _profile_widget_paths())
        finally:
            await _close_all(app)

        # Profile saves are debounced (1 s); give the pending save time to land.
        await asyncio.sleep(2.5)
        saved = _profile_widget_paths()
        assert not any(Path(p).name == folder for p in saved), (
            f"Close All left widget {folder} in profiles.json: {saved}"
        )
