"""Spawn ScreenPlayApp with --tester-port for chuck-driven UI tests.

The app binary path can be overridden via SCREENPLAY_APP env var. Otherwise
we search Build/MSVC_{Release,Debug}/ScreenPlay/ScreenPlayApp.exe.

A free TCP port is picked per session and passed via --tester-port so leftover
processes and parallel runs don't collide. The Qt bin dir is prepended to
PATH from the build's CMakeCache.txt so the spawned process finds its DLLs.
"""
from __future__ import annotations

import asyncio
import json
import os
import re
import socket
import subprocess
import sys
import time
from collections.abc import Iterator
from contextlib import closing, contextmanager
from pathlib import Path

import pytest
from helpers import sandbox_profile_path, sandbox_settings_path

# chuck commands that emulate user input — only these get slow-motion pacing.
_INTERACTION_COMMANDS = {"click", "keys", "drag", "swipe"}


@pytest.fixture(autouse=True)
def _slowmo(monkeypatch: pytest.MonkeyPatch) -> None:
    """Pace chuck interactions like a human user.

    SCREENPLAY_TEST_SLOWMO_MS > 0 adds a pause after every click/keys/drag/
    swipe so UI animations (300 ms StackView transitions, drawer slides)
    visibly complete. The workspace .env sets it for VS Code Testing-panel
    runs; plain terminal/CI runs default to 0 (fastest).
    """
    ms = int(os.environ.get("SCREENPLAY_TEST_SLOWMO_MS", "0"))
    if ms <= 0:
        return
    from chuck.client import Client

    orig_call = Client.call

    async def paced_call(self, method, **params):  # noqa: ANN001, ANN003
        result = await orig_call(self, method, **params)
        if method in _INTERACTION_COMMANDS:
            await asyncio.sleep(ms / 1000)
        return result

    monkeypatch.setattr(Client, "call", paced_call)

REPO_ROOT = Path(__file__).resolve().parents[4]


def _find_app() -> Path:
    explicit = os.environ.get("SCREENPLAY_APP")
    if explicit:
        p = Path(explicit)
        if p.is_file():
            return p
        raise FileNotFoundError(f"SCREENPLAY_APP={explicit} is not a file")

    exe_name = "ScreenPlayApp.exe" if sys.platform == "win32" else "ScreenPlayApp"
    candidates = [
        REPO_ROOT / "Build" / "MSVC_Release" / "ScreenPlay" / exe_name,
        REPO_ROOT / "Build" / "MSVC_Debug" / "ScreenPlay" / exe_name,
        REPO_ROOT / "build" / "ScreenPlay" / exe_name,
    ]
    candidates.extend(REPO_ROOT.glob(f"Build/**/{exe_name}"))
    # On macOS the app is a bundle named ScreenPlay.app.
    candidates.extend(REPO_ROOT.glob("Build/*/ScreenPlay.app/Contents/MacOS/ScreenPlay"))
    for c in candidates:
        if c.is_file():
            return c
    raise FileNotFoundError(
        f"Could not locate {exe_name}. Build the ScreenPlayApp target or set "
        "SCREENPLAY_APP to the binary path."
    )


def _qt_bin_from_cache(app_exe: Path) -> Path | None:
    """Resolve the Qt bin dir from the build's CMakeCache.txt."""
    cache = app_exe.parent.parent / "CMakeCache.txt"
    if not cache.is_file():
        return None
    match = re.search(
        r"^Qt6Core_DIR:PATH=(.+)$",
        cache.read_text(encoding="utf-8", errors="replace"),
        re.MULTILINE,
    )
    if not match:
        return None
    qt_root = Path(match.group(1)).resolve().parent.parent.parent
    qt_bin = qt_root / "bin"
    return qt_bin if qt_bin.is_dir() else None


def _pick_free_port() -> int:
    with closing(socket.socket(socket.AF_INET, socket.SOCK_STREAM)) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def _wait_for_port(port: int, timeout_s: float = 20.0) -> None:
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        with closing(socket.socket(socket.AF_INET, socket.SOCK_STREAM)) as s:
            s.settimeout(0.5)
            try:
                s.connect(("127.0.0.1", port))
                return
            except OSError:
                time.sleep(0.2)
    raise RuntimeError(f"ScreenPlayApp did not open port {port} within {timeout_s}s")


def _wipe_sandbox_profile() -> None:
    """Delete the persisted profiles.json in the Qt test-mode appdata.

    The sandbox survives between runs, so wallpapers a previous test saved
    would auto-restore on the next app start — a startup race every test
    would have to defend against. Wiping it gives each test the app's
    first-run state (one empty full-day timeline section). license.json is
    left alone; main.cpp re-mirrors it anyway.
    """
    profile = sandbox_profile_path()
    if profile is not None:
        profile.unlink(missing_ok=True)
        for suffix in ("", "-wal", "-shm"):
            (profile.parent / f"content_usage.sqlite{suffix}").unlink(missing_ok=True)


def _seed_sandbox_profile(profile: dict | bytes) -> None:
    path = sandbox_profile_path()
    if path is None:
        pytest.skip("isolated appdata path is not known on this platform")
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(profile, bytes):
        path.write_bytes(profile)
    else:
        path.write_text(json.dumps(profile, indent=4), encoding="utf-8")


@contextmanager
def _run_app(profile: dict | bytes | None = None) -> Iterator[int]:
    app_exe = _find_app()
    port = _pick_free_port()
    if profile is None:
        _wipe_sandbox_profile()
    else:
        _seed_sandbox_profile(profile)
    env = os.environ.copy()
    qt_bin = _qt_bin_from_cache(app_exe)
    if qt_bin is not None:
        env["PATH"] = f"{qt_bin}{os.pathsep}{env.get('PATH', '')}"

    proc = subprocess.Popen(
        # --isolated-appdata redirects profiles.json, settings.ini and logs to
        # Qt's test-mode directories so test runs never touch (or destroy) the
        # user's real profile or settings.
        [str(app_exe), f"--tester-port={port}", "--isolated-appdata"],
        env=env,
        cwd=str(app_exe.parent),
    )
    try:
        _wait_for_port(port)
        yield port
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=8)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=2)


@contextmanager
def _sandbox_content_path(content_dir: Path) -> Iterator[None]:
    """Point the sandboxed settings.ini's content folders at temporary ones for
    the run, restoring the file afterwards: ScreenPlayContentPath at content_dir
    and SteamWorkshopPath at an empty "workshop" folder next to it.

    A dev build counts as the Steam version, so without this the app would list
    this machine's real Workshop downloads.
    """
    settings = sandbox_settings_path()
    if settings is None:
        yield
        return
    original = settings.read_bytes() if settings.is_file() else None
    workshop_dir = content_dir.parent / "workshop"
    workshop_dir.mkdir(exist_ok=True)
    _write_ini_value(settings, "ScreenPlayContentPath", content_dir.as_posix())
    _write_ini_value(settings, "SteamWorkshopPath", workshop_dir.as_posix())
    try:
        yield
    finally:
        if original is None:
            settings.unlink(missing_ok=True)
        else:
            settings.write_bytes(original)


@pytest.fixture
def harness_port(tmp_path: Path) -> Iterator[int]:
    """Run the app with an empty user content folder; only the shipped example
    content is listed."""
    content_dir = tmp_path / "content"
    content_dir.mkdir()
    with _sandbox_content_path(content_dir), _run_app() as port:
        yield port


@pytest.fixture
def seeded_profile_harness(request: pytest.FixtureRequest, tmp_path: Path) -> Iterator[int]:
    """Run the app with profiles.json pre-seeded from the indirect parameter,
    a callable that receives tmp_path and returns the profile dict, or raw
    bytes to seed a broken file.

        @pytest.mark.parametrize("seeded_profile_harness", [make_profile], indirect=True)
    """
    profile = request.param(tmp_path)
    content_dir = tmp_path / "content"
    content_dir.mkdir()
    with _sandbox_content_path(content_dir), _run_app(profile) as port:
        yield port


@pytest.fixture
def user_content_harness(tmp_path: Path) -> Iterator[tuple[int, Path]]:
    """Run the app with a temporary, empty user content folder.

    Yields (port, content_dir). The app is already running, so after copying
    content into content_dir reload the list (F5). Shipped example content
    still loads alongside.
    """
    if sandbox_settings_path() is None:
        pytest.skip("isolated appdata path is only known on Windows")
    content_dir = tmp_path / "content"
    content_dir.mkdir()
    with _sandbox_content_path(content_dir), _run_app() as port:
        yield port, content_dir


def _write_ini_value(path: Path, key: str, value: str) -> None:
    """Set key in the [General] section of a QSettings ini, keeping the rest."""
    lines = path.read_text(encoding="utf-8").splitlines() if path.is_file() else []
    out: list[str] = []
    in_general = False
    written = False
    for line in lines:
        stripped = line.strip()
        if stripped.startswith("["):
            if in_general and not written:
                out.append(f"{key}={value}")
                written = True
            in_general = stripped == "[General]"
        elif in_general and stripped.split("=", 1)[0] == key:
            continue
        out.append(line)
    if not written:
        if not any(line.strip() == "[General]" for line in lines):
            out.insert(0, "[General]")
            out.insert(1, f"{key}={value}")
        else:
            out.append(f"{key}={value}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(out) + "\n", encoding="utf-8")
