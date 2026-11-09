# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""A timeline section that fails to load must not leave a hole in the day.

The app is started with a profile whose last (or middle) section points at a
wallpaper file that no longer exists. Loading skips that section; before the
fix the profile was then saved with the gap, and no section was active while
the clock was inside it. Now the neighbouring section is stretched over the
gap, the current time always has an active section, and the repaired timeline
is written back to profiles.json.

A profiles.json that cannot be parsed at all (zero-filled or cut off by a
crash) is reset to the default and loaded, so the timeline is never empty.
"""
from __future__ import annotations

import asyncio
import datetime as _dt
import json
from pathlib import Path

import pytest
from chuck import ChuckClient
from helpers import MANAGER, sandbox_profile_path


def _section(start: str, end: str, wallpaper: list[dict] | None = None) -> dict:
    return {"startTime": start, "endTime": end, "wallpaper": wallpaper or []}


def _missing_wallpaper(tmp_path: Path) -> list[dict]:
    return [{
        "absolutePath": (tmp_path / "removed_workshop_item").as_posix(),
        "file": "missing.mp4",
        "fillMode": "Cover",
        "isLooping": True,
        "monitors": [0],
        "properties": {},
        "title": "Removed workshop item",
        "type": "VideoWallpaper",
        "volume": 1,
    }]


def _profile(sections: list[dict]) -> dict:
    return {
        "profiles": [{"name": "default", "timelineWallpaper": sections, "widgets": []}],
        "version": "2.0.0",
    }


def missing_last_section(tmp_path: Path) -> dict:
    return _profile([
        _section("00:00:00", "05:00:00"),
        _section("05:00:00", "08:45:00"),
        _section("08:45:00", "23:59:59", _missing_wallpaper(tmp_path)),
    ])


def missing_middle_section(tmp_path: Path) -> dict:
    return _profile([
        _section("00:00:00", "05:00:00"),
        _section("05:00:00", "08:45:00", _missing_wallpaper(tmp_path)),
        _section("08:45:00", "23:59:59"),
    ])


EXPECTED = {
    missing_last_section: [("00:00:00", "05:00:00"), ("05:00:00", "23:59:59")],
    missing_middle_section: [("00:00:00", "08:45:00"), ("08:45:00", "23:59:59")],
}


def _index_for_now(ranges: list[tuple[str, str]]) -> int:
    now = _dt.datetime.now().time().replace(microsecond=0)
    for i, (start, end) in enumerate(ranges):
        if _dt.time.fromisoformat(start) <= now < _dt.time.fromisoformat(end):
            return i
    return len(ranges) - 1


async def _saved_ranges(timeout_s: float = 5) -> list[tuple[str, str]]:
    """The section ranges in the sandboxed profiles.json, once it no longer
    holds the broken section."""
    path = sandbox_profile_path()
    deadline = asyncio.get_running_loop().time() + timeout_s
    ranges: list[tuple[str, str]] = []
    while True:
        try:
            profile = json.loads(path.read_text(encoding="utf-8"))
            sections = profile["profiles"][0]["timelineWallpaper"]
            ranges = [(s["startTime"], s["endTime"]) for s in sections]
        except (OSError, ValueError, KeyError, IndexError):
            pass
        if len(ranges) == 2 or asyncio.get_running_loop().time() > deadline:
            return ranges
        await asyncio.sleep(0.2)


@pytest.mark.asyncio
@pytest.mark.parametrize(
    "seeded_profile_harness",
    [missing_last_section, missing_middle_section],
    indirect=True,
    ids=["missing_last", "missing_middle"],
)
async def test_unloadable_section_does_not_leave_a_gap(
    seeded_profile_harness: int, request: pytest.FixtureRequest
) -> None:
    expected = EXPECTED[request.node.callspec.params["seeded_profile_harness"]]

    async with ChuckClient(port=seeded_profile_harness) as app:
        await app.wait(MANAGER, property="timelineSectionCount", value=len(expected), timeout=10000)

        sections = await app.invoke(MANAGER, "timelineSections")
        assert [(s["startTime"], s["endTime"]) for s in sections] == expected
        assert [s["index"] for s in sections] == list(range(len(expected)))

        # Before the fix the "missing_last" case had no section for any time
        # after 08:45, so the 250 ms rotation check never found one to activate.
        await app.wait(MANAGER, property="activeTimelineIndex", value=_index_for_now(expected), timeout=5000)

        assert await _saved_ranges() == expected


def zero_filled_profile(tmp_path: Path) -> bytes:
    # What a hard reset leaves behind when the file size was written but the
    # data never reached the disk.
    return b"\0" * 4096


def truncated_profile(tmp_path: Path) -> bytes:
    return json.dumps(missing_last_section(tmp_path)).encode()[:120]


@pytest.mark.asyncio
@pytest.mark.parametrize(
    "seeded_profile_harness",
    [zero_filled_profile, truncated_profile],
    indirect=True,
    ids=["zero_filled", "truncated"],
)
async def test_broken_profile_resets_to_one_timeline(seeded_profile_harness: int) -> None:
    # Before the fix the default profiles.json was written, but not loaded,
    # so the timeline stayed empty until the next start.
    async with ChuckClient(port=seeded_profile_harness) as app:
        await app.wait(MANAGER, property="timelineSectionCount", value=1, timeout=10000)
        await app.wait(MANAGER, property="activeTimelineIndex", value=0, timeout=5000)

    profile = json.loads(sandbox_profile_path().read_text(encoding="utf-8"))
    assert len(profile["profiles"][0]["timelineWallpaper"]) == 1
