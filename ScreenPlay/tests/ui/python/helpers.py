"""Shared chuck helpers for the ScreenPlay UI tests.

All helpers target the *drawer* Timeline instance (objectNamePrefix
"drawerTimeline"); the ContentSettings view hosts a second instance with a
different prefix.
"""
from __future__ import annotations

import asyncio
import json
import os
import re
import socket
import subprocess
import sys
from collections.abc import AsyncIterator
from contextlib import asynccontextmanager
from pathlib import Path

import pytest
from chuck import ChuckClient

# C++ singleton with the timeline/wallpaper state (chuck dotted addressing).
MANAGER = "@ScreenPlay/App.screenPlayManager"

# ScreenPlay::ContentTypes::InstalledType enum values (contenttypes.h).
TYPE_VIDEO_WALLPAPER = 1
TYPE_QML_WALLPAPER = 2
TYPE_HTML_WALLPAPER = 3
TYPE_GODOT_WALLPAPER = 4
TYPE_GIF_WALLPAPER = 5
TYPE_WEBSITE_WALLPAPER = 6
TYPE_QML_WIDGET = 7
TYPE_HTML_WIDGET = 8

# ScreenPlay::ContentTypes::ExampleContent enum values (contenttypes.h). These
# tag the wallpapers/widgets shipped in Content/, so tests can address a
# specific, guaranteed piece of content instead of assuming the user's library.
EXAMPLE_USER_INSTALLED = 0
EXAMPLE_VIDEO_ASTRONAUT_VP9 = 1
EXAMPLE_VIDEO_NEBULA_H264 = 2
EXAMPLE_VIDEO_SHAPES_AV1 = 3
EXAMPLE_HTML = 4
EXAMPLE_QML = 5
EXAMPLE_QML_PARTICLES = 6
EXAMPLE_GODOT = 7
EXAMPLE_WIDGET_ANALOG_CLOCK = 8
EXAMPLE_WIDGET_DIGITAL_CLOCK = 9
EXAMPLE_WIDGET_HELLO_WORLD = 10
EXAMPLE_WIDGET_RSS_GUARDIAN = 11
EXAMPLE_WIDGET_RSS_HACKERNEWS = 12
EXAMPLE_WIDGET_SYSTEM_STATS = 13
EXAMPLE_WIDGET_WEATHER = 14
EXAMPLE_WIDGET_XKCD = 15
EXAMPLE_WIDGET_YEAR_COUNTDOWN = 16
EXAMPLE_WIDGET_AUDIO_BARS = 17
EXAMPLE_WIDGET_AUDIO_SHADER = 18
EXAMPLE_WIDGET_CPU_CORES = 19
EXAMPLE_WIDGET_NETWORK_SPEED = 20
EXAMPLE_WIDGET_BATTERY = 21
EXAMPLE_WIDGET_DISK_USAGE = 22
EXAMPLE_WIDGET_CALENDAR = 23
EXAMPLE_WIDGET_SUN_MOON = 24
EXAMPLE_WIDGET_NOW_PLAYING = 25
EXAMPLE_WIDGET_WIFI = 26
EXAMPLE_WIDGET_TWITCH_LIVE = 27
EXAMPLE_WIDGET_TWITCH_ALERT = 28
EXAMPLE_WIDGET_HOME_ASSISTANT = 29
EXAMPLE_WIDGET_GPU_USAGE = 30
EXAMPLE_WIDGET_BAMBULAB = 31
EXAMPLE_WIDGET_FRITZBOX_NETWORK = 32
EXAMPLE_WIDGET_FRITZBOX_CALLS = 33
EXAMPLE_WIDGET_FRITZBOX_PHONE = 34


def sandbox_appdata_dir() -> Path | None:
    """The app's --isolated-appdata dir (Qt test-mode AppLocalDataLocation),
    holding the sandboxed profiles.json and settings.ini. None on Linux, where
    the path is not wired up yet."""
    if sys.platform == "darwin":
        # Qt's test mode moves the whole home-relative path under ~/.qttest.
        return Path.home() / ".qttest" / "Library" / "Application Support" / "ScreenPlay" / "ScreenPlay"
    if sys.platform != "win32":
        return None
    local = os.environ.get("LOCALAPPDATA")
    if not local:
        return None
    return Path(local) / "qttest" / "ScreenPlay" / "ScreenPlay"


def sandbox_profile_path() -> Path | None:
    base = sandbox_appdata_dir()
    return base / "profiles.json" if base else None


def sandbox_settings_path() -> Path | None:
    base = sandbox_appdata_dir()
    return base / "settings.ini" if base else None


# QML GridView.PositionMode values for positionViewAtIndex.
_GRID_BEGINNING = 0
_GRID_CONTAIN = 4


async def _grid_props(app: ChuckClient, index: int, props: str) -> dict | None:
    """Read a grid delegate's props, scrolling it into existence if needed.

    Only instantiated delegates are readable, and the grid only instantiates
    what is near the viewport, so an index past the visible rows is scrolled to
    first. Returns None when the index is past the end of the model.
    """
    try:
        return await app.get(f"installedItem{index}", props=props)
    except Exception:
        pass
    count = (await app.get("gridView", props="count"))["count"]
    if index >= count:
        return None
    await app.invoke("gridView", "positionViewAtIndex", index, _GRID_BEGINNING)
    try:
        return await app.get(f"installedItem{index}", props=props)
    except Exception:
        return None


async def _show_grid_index(app: ChuckClient, index: int) -> None:
    """Scroll so the delegate at index is fully visible, ready to be clicked."""
    await app.invoke("gridView", "positionViewAtIndex", index, _GRID_CONTAIN)
    await app.wait("gridView", property="moving", value=False, timeout=5000)


async def show_grid_index_above_drawer(app: ChuckClient, index: int) -> None:
    """Scroll the delegate at index to the top of the grid.

    The open drawer covers the bottom 300 px of the grid, so an item that
    _show_grid_index only scrolled into view can sit underneath it and a click
    lands on the drawer instead. The grid's 300 px footer leaves room to
    scroll even the last row above it.
    """
    await app.invoke("gridView", "positionViewAtIndex", index, _GRID_BEGINNING)
    await app.wait("gridView", property="moving", value=False, timeout=5000)


async def find_index_by_example(app: ChuckClient, example: int, scan: int = 60) -> int | None:
    """Return the grid index whose exampleContent tag matches, or None.

    The match is scrolled fully into view so the caller can click it.
    """
    for i in range(scan):
        props = await _grid_props(app, i, "exampleContent")
        if props is None:
            break
        if props["exampleContent"] == example:
            await _show_grid_index(app, i)
            return i
    return None


async def find_index(app: ChuckClient, predicate, scan: int = 80) -> int | None:
    """Return the first grid index whose delegate props satisfy predicate(props),
    or None, scrolled fully into view. Reads title/type/exampleContent/absoluteStoragePath."""
    for i in range(scan):
        props = await _grid_props(app, i, "title,type,exampleContent,absoluteStoragePath")
        if props is None:
            break
        if predicate(props):
            await _show_grid_index(app, i)
            return i
    return None


async def open_item_drawer(app: ChuckClient, index: int) -> None:
    """Open the drawer for a specific installed grid item and wait until usable."""
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.wait(f"installedItem{index}", timeout=10000)
    await app.click(f"installedItem{index}")
    await app.wait("installedDrawer", property="visible", value=True, timeout=10000)
    await app.wait("drawerTimelineIndicator0", timeout=10000)
    # Drawer open transition has to settle before isOnScreen accepts inner items.
    await asyncio.sleep(1.0)


async def manager_state(app: ChuckClient) -> dict:
    """Snapshot of the manager's test-relevant state."""
    return await app.get(
        MANAGER,
        props="runningWallpapers,activeWallpaperCounter,activeTimelineIndex,timelineSectionCount",
    )


def active_wallpapers(state: dict) -> list[dict]:
    """runningWallpapers entries whose section and process are fully Active."""
    return [
        w for w in state["runningWallpapers"]
        if w["sectionState"] == "Active" and w["state"] == "Active"
    ]


async def timeline_length(app: ChuckClient) -> int:
    return (await app.get("drawerTimelineRoot", props="length"))["length"]


async def wait_timeline_length(app: ChuckClient, value: int, timeout_ms: int = 5000) -> None:
    await app.wait("drawerTimelineRoot", property="length", value=value, timeout=timeout_ms)


async def open_first_item_drawer(app: ChuckClient) -> None:
    """Click the first installed item and wait until its drawer is usable."""
    await open_item_drawer(app, 0)


async def open_drawer_and_reset(app: ChuckClient, index: int = 0) -> None:
    """Open an installed item's drawer and reset all timeline sections.

    After reset the timeline has exactly one default section spanning 00:00:00
    to 23:59:59, regardless of whatever was previously persisted.
    """
    await open_item_drawer(app, index)
    await app.click("drawerTimelineBtnReset")
    await wait_timeline_length(app, 1, timeout_ms=10000)


async def open_example_drawer(app: ChuckClient, example: int = EXAMPLE_VIDEO_NEBULA_H264) -> int:
    """Open the drawer for a shipped example (a video by default) and return
    its grid index. Skips the test if that example is not present.

    Tests must never assume `installedItem0` is launchable — with example
    content enabled the top of the grid can be e.g. the Godot example, whose
    launch opens a modal export dialog.
    """
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    index = await find_index_by_example(app, example)
    if index is None:
        pytest.skip("required example content not present (is it enabled/shipped?)")
    await open_item_drawer(app, index)
    return index


async def open_example_drawer_and_reset(app: ChuckClient, example: int = EXAMPLE_VIDEO_NEBULA_H264) -> int:
    """open_example_drawer + reset the timeline to a single full-day section."""
    index = await open_example_drawer(app, example)
    await app.click("drawerTimelineBtnReset")
    await wait_timeline_length(app, 1, timeout_ms=10000)
    return index


async def drag_handle_to_relative(app: ChuckClient, handle: str, target_rel: float) -> None:
    """Drag a timeline handle to ~target_rel (0..1) using pixel-offset drag.

    The handle snaps to 15-minute marks, so the final position can deviate by
    up to 450 s from target_rel — callers must leave margin for that.
    """
    props = await app.get(handle, props="x,lineWidth,endSeconds")
    delta_px = round(target_rel * props["lineWidth"] - props["x"])
    await app.drag(handle, by=(delta_px, 0))
    await asyncio.sleep(0.3)


async def open_settings_section(app: ChuckClient, section: str) -> None:
    """Open Settings and scroll to a section, like "settingsPhone"."""
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    await app.click("Settings")
    await app.wait(section, property="visible", value=True, timeout=5000)
    await app.wait("stackView", property="busy", value=False, timeout=5000)
    y = (await app.get(section, props="y"))["y"]
    await app.set("settingsFlickable", "contentY", y)
    await asyncio.sleep(0.3)


async def open_accounts(app: ChuckClient) -> None:
    """Open Settings and scroll to the Accounts section."""
    await open_settings_section(app, "settingsAccounts")


async def choose_add_account(app: ChuckClient, item: str) -> None:
    """Pick a service from the Add account menu in Settings ▸ Accounts, like
    "accountsAddHomeAssistant"."""
    await app.click("accountsAdd")
    await app.wait("accountsAddMenu", property="opened", value=True, timeout=3000)
    await app.click(item)


async def start_example_widget(app: ChuckClient, example: int) -> bool:
    """Start the shipped example widget from the Installed tab. False when it
    is not in the list."""
    await app.click("Installed")
    await app.wait("gridView", property="visible", value=True, timeout=10000)
    index = await find_index_by_example(app, example)
    if index is None:
        return False
    item = f"installedItem{index}"
    for _ in range(25):
        await app.hover(item)
        try:
            await app.click("btnStartWidget", root=item)
            break
        except Exception:  # noqa: BLE001 - the button shows only on hover
            await asyncio.sleep(0.2)
    await app.wait(MANAGER, property="activeWidgetsCounter", value=1, timeout=20000)
    return True


async def widget_tester_port(app: ChuckClient, folder: str, timeout_s: float = 10) -> int:
    """Port of the chuck server inside the running widget from Content/<folder>.

    The manager gives every widget and wallpaper process its own tester
    server while it runs under chuck itself, so a test can connect a second
    ChuckClient to drive the widget's window (edit chrome, content)."""
    for _ in range(int(timeout_s / 0.25)):
        port = await app.invoke(MANAGER, "widgetTesterPort", folder)
        if port:
            return int(port)
        await asyncio.sleep(0.25)
    pytest.fail(f"no tester port for widget {folder}")


async def set_widget_value(app: ChuckClient, folder: str, category: str, key: str, value) -> None:
    """Changes a setting of the running widget from Content/<folder>, the way
    its settings on the Configure page do."""
    widgets = (await app.get(MANAGER, props="runningWidgets"))["runningWidgets"]
    app_id = next((w["appID"] for w in widgets if Path(w["absolutePath"]).name == folder), None)
    if app_id is None:
        pytest.fail(f"widget {folder} is not running")
    assert await app.invoke(MANAGER, "setWidgetValue", app_id, key, value, category)


async def wallpaper_tester_port(app: ChuckClient, monitor: int = 0, timeout_s: float = 10) -> int:
    """Port of the chuck server inside the wallpaper on the given monitor.
    Godot wallpapers have none."""
    for _ in range(int(timeout_s / 0.25)):
        port = await app.invoke(MANAGER, "wallpaperTesterPort", monitor)
        if port:
            return int(port)
        await asyncio.sleep(0.25)
    pytest.fail(f"no tester port for the wallpaper on monitor {monitor}")


_REPO_ROOT = Path(__file__).resolve().parents[4]


def _free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


@asynccontextmanager
async def standalone_widget(folder: str, settings: dict | None = None, accounts_scope: str = "Test-standalone") -> AsyncIterator[ChuckClient]:
    """The widget from Content/<folder> on its own, without ScreenPlay, with
    settings as if ScreenPlay sent them. Faster than starting it through the
    app, and it never sees the user's own accounts."""
    exe_name = "SPWidget.exe" if sys.platform == "win32" else "SPWidget"
    exes = sorted(_REPO_ROOT.glob(f"Build/*/ScreenPlayWidget/{exe_name}"), key=lambda p: p.stat().st_mtime, reverse=True)
    if not exes:
        pytest.skip("SPWidget is not built")
    exe = exes[0]
    env = dict(os.environ, SCREENPLAY_ACCOUNTS_SCOPE=accounts_scope)
    cache = exe.parent.parent / "CMakeCache.txt"
    match = re.search(r"^Qt6Core_DIR:PATH=(.+)$", cache.read_text(encoding="utf-8", errors="replace"), re.MULTILINE) if cache.is_file() else None
    if match:
        env["PATH"] = str(Path(match.group(1)).resolve().parent.parent.parent / "bin") + os.pathsep + env.get("PATH", "")
    port = _free_port()
    command = [
        str(exe), "--standalone",
        "--projectpath", (_REPO_ROOT / "Content" / folder).as_posix(),
        "--appID", f"test_{folder}", "--type", "QMLWidget",
        "--posX", "100", "--posY", "100",
        "--tester-port", str(port),
    ]
    if settings:
        command += ["--settings", json.dumps(settings)]
    process = subprocess.Popen(command, env=env)
    try:
        async with child_client(port) as widget:
            yield widget
    finally:
        process.terminate()
        process.wait(timeout=10)


@asynccontextmanager
async def child_client(port: int, timeout_s: float = 15) -> AsyncIterator[ChuckClient]:
    """Connected ChuckClient for a child process's tester server, retrying
    while the process is still starting up."""
    last: Exception | None = None
    for _ in range(int(timeout_s / 0.25)):
        client = ChuckClient(port=port)
        try:
            await client.__aenter__()
        except Exception as error:  # noqa: BLE001 - not listening yet
            last = error
            await asyncio.sleep(0.25)
            continue
        try:
            yield client
        finally:
            await client.__aexit__(None, None, None)
        return
    pytest.fail(f"could not connect to the child tester on port {port}: {last}")


def _window_of_port(port: int) -> int | None:
    """The largest visible top-level window of the process listening on port.
    Windows only."""
    import ctypes
    import ctypes.wintypes as wt

    netstat = subprocess.run(["netstat", "-ano", "-p", "tcp"], capture_output=True, text=True).stdout
    pid = next((int(p[4]) for p in map(str.split, netstat.splitlines())
                if len(p) >= 5 and p[1].endswith(f":{port}") and p[3] == "LISTENING"), None)
    if pid is None:
        return None
    windows = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def visit(hwnd, _):
        owner = wt.DWORD()
        ctypes.windll.user32.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid and ctypes.windll.user32.IsWindowVisible(hwnd):
            rect = wt.RECT()
            ctypes.windll.user32.GetWindowRect(hwnd, ctypes.byref(rect))
            windows.append(((rect.right - rect.left) * (rect.bottom - rect.top), hwnd))
        return True

    ctypes.windll.user32.EnumWindows(visit, 0)
    return max(windows, default=(0, None))[1]


class _WindowGrabber:
    """Draws one window, title bar included, into an image with PrintWindow.
    Unlike a screen grab it never shows other windows that cover it."""

    def __init__(self, hwnd: int) -> None:
        import ctypes
        import ctypes.wintypes as wt

        self._ct, self._wt = ctypes, wt
        self._user32, self._gdi32 = ctypes.windll.user32, ctypes.windll.gdi32
        self._user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # per monitor v2, physical pixels
        for fn, res, args in (
            (self._user32.GetDC, ctypes.c_void_p, [ctypes.c_void_p]),
            (self._user32.ReleaseDC, ctypes.c_int, [ctypes.c_void_p, ctypes.c_void_p]),
            (self._user32.PrintWindow, wt.BOOL, [ctypes.c_void_p, ctypes.c_void_p, wt.UINT]),
            (self._gdi32.CreateCompatibleDC, ctypes.c_void_p, [ctypes.c_void_p]),
            (self._gdi32.CreateCompatibleBitmap, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]),
            (self._gdi32.SelectObject, ctypes.c_void_p, [ctypes.c_void_p, ctypes.c_void_p]),
            (self._gdi32.GetDIBits, ctypes.c_int, [ctypes.c_void_p, ctypes.c_void_p, wt.UINT, wt.UINT, ctypes.c_void_p, ctypes.c_void_p, wt.UINT]),
            (self._gdi32.DeleteObject, wt.BOOL, [ctypes.c_void_p]),
            (self._gdi32.DeleteDC, wt.BOOL, [ctypes.c_void_p]),
        ):
            fn.restype, fn.argtypes = res, args
        self._hwnd = ctypes.c_void_p(hwnd)

    def grab(self):
        from PIL import Image

        ct, wt = self._ct, self._wt
        rect, frame = wt.RECT(), wt.RECT()
        self._user32.GetWindowRect(self._hwnd, ct.byref(rect))
        # The extended frame bounds leave out the invisible resize border
        # that GetWindowRect counts in.
        ct.windll.dwmapi.DwmGetWindowAttribute(self._hwnd, 9, ct.byref(frame), ct.sizeof(frame))
        width, height = rect.right - rect.left, rect.bottom - rect.top
        screen = self._user32.GetDC(None)
        dc = self._gdi32.CreateCompatibleDC(screen)
        bitmap = self._gdi32.CreateCompatibleBitmap(screen, width, height)
        self._gdi32.SelectObject(dc, bitmap)
        self._user32.PrintWindow(self._hwnd, dc, 2)  # PW_RENDERFULLCONTENT, needed for GPU-drawn windows
        header = (ct.c_uint32 * 10)(40, width, ct.c_uint32(-height).value, 1 | (32 << 16), 0, 0, 0, 0, 0, 0)
        pixels = ct.create_string_buffer(width * height * 4)
        self._gdi32.GetDIBits(dc, bitmap, 0, height, pixels, header, 0)
        self._gdi32.DeleteObject(bitmap)
        self._gdi32.DeleteDC(dc)
        self._user32.ReleaseDC(None, screen)
        image = Image.frombuffer("RGB", (width, height), pixels.raw, "raw", "BGRX", 0, 1)
        left, top = frame.left - rect.left, frame.top - rect.top
        return image.crop((left, top, left + (frame.right - frame.left) // 2 * 2, top + (frame.bottom - frame.top) // 2 * 2))


@asynccontextmanager
async def record_window(client: ChuckClient, port: int, name: str, fps: int = 30) -> AsyncIterator[None]:
    """Records the window behind client (tester port port) to
    <SCREENPLAY_RECORD_DIR>/<name>.mp4 while the block runs. Does nothing when
    SCREENPLAY_RECORD_DIR is not set, so normal test runs stay fast.

    On Windows the whole window is recorded, title bar included, and only
    that window, even when others cover it. Elsewhere the frames are chuck
    screenshots of the window content."""
    out_dir = os.environ.get("SCREENPLAY_RECORD_DIR")
    if not out_dir:
        yield
        return
    out = Path(out_dir) / f"{name}.mp4"
    hwnd = _window_of_port(port) if sys.platform == "win32" else None
    grabber = _WindowGrabber(hwnd) if hwnd else None
    frames_dir = Path(out_dir) / f"{name}_frames"
    frames_dir.mkdir(parents=True, exist_ok=True)
    for old in frames_dir.glob("*.png"):
        old.unlink()
    stop = asyncio.Event()

    def save_frame(path: Path) -> None:
        grabber.grab().save(path, compress_level=1)

    async def grab() -> tuple[int, float]:
        loop = asyncio.get_running_loop()
        start = loop.time()
        count = 0
        while not stop.is_set():
            path = frames_dir / f"{count:05d}.png"
            if grabber:
                await asyncio.to_thread(save_frame, path)
            else:
                await client.screenshot(save_to=path)
            count += 1
            await asyncio.sleep(max(0.0, count / fps - (loop.time() - start)))
        return count, loop.time() - start

    task = asyncio.create_task(grab())
    try:
        yield
    finally:
        stop.set()
        count, seconds = await task
    # Grabbing a big window can be slower than fps; encode at the rate that was
    # really reached so the clip plays in real time.
    subprocess.run(
        ["ffmpeg", "-y", "-loglevel", "error", "-framerate", f"{count / seconds:.3f}", "-i", str(frames_dir / "%05d.png"),
         "-vf", "scale=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p", "-r", str(fps), "-c:v", "libx264", "-crf", "23",
         "-preset", "slow", "-movflags", "+faststart", "-an", str(out)],
        check=True,
    )
