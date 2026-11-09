# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""The error popup can copy its messages, to paste them into a forum post.

A profile with a missing wallpaper makes the app report errors at startup.
"""
from __future__ import annotations

import asyncio
import subprocess
import sys
from pathlib import Path

import pytest
from chuck import ChuckClient
from test_timeline_repair import missing_middle_section


def _read_clipboard() -> str:
    return subprocess.run(
        ["powershell", "-NoProfile", "-Command", "Get-Clipboard -Raw"],
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=True,
    ).stdout


@pytest.mark.asyncio
@pytest.mark.parametrize("seeded_profile_harness", [missing_middle_section], indirect=True)
async def test_copy_error_messages(seeded_profile_harness: int, tmp_path: Path) -> None:
    if sys.platform != "win32":
        pytest.skip("reads the clipboard through PowerShell")

    async with ChuckClient(port=seeded_profile_harness) as app:
        await app.wait("errorManagerPopup", property="opened", value=True, timeout=15000)
        await app.screenshot(save_to=tmp_path / "error_popup.png")

        await app.click("copyErrorsButton")
        await app.wait("copyErrorsButton", property="text", value="Copied", timeout=3000)

        lines = await asyncio.to_thread(_read_clipboard)
        assert "Failed to load timeline wallpaper" in lines
        assert "could not be loaded" in lines

        await app.wait("copyErrorsButton", property="text", value="Copy errors", timeout=5000)
