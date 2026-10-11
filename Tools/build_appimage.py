#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Build a self-contained ScreenPlay AppImage.
#
# The app compiles its own Qt (via aqt) and vcpkg dependencies, so there is no
# system runtime to rely on: this script assembles every binary, Qt library,
# QML module, the ffmpeg/ffprobe static builds and (optionally) the Godot
# wallpaper backend into a single AppDir and packs it with linuxdeploy.
#
# Usage:
#   uv run Tools/build_appimage.py                       # full build + package
#   uv run Tools/build_appimage.py --skip-build          # reuse existing build
#   uv run Tools/build_appimage.py --no-godot            # smaller, no Godot backend
#
import argparse
import os
import platform
import shutil
import stat
import sys
from pathlib import Path

import defines
from rich_console import console
from rich.panel import Panel
from execute_util import execute
from download_util import stream_download
from util import cd_repo_root_path, get_latest_git_tag, parse_semver, semver_to_string, sha256

# linuxdeploy + its Qt plugin. The "continuous" tag is the upstream-recommended
# stable channel for these tools.
LINUXDEPLOY_URL = "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
LINUXDEPLOY_QT_URL = "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"

APP_ID = "app.screen_play.ScreenPlay"
# The main manager binary. The CMake target ScreenPlayApp installs under this
# name on Linux (Windows/macOS rename it to "ScreenPlay" during deploy).
MAIN_EXECUTABLE = "ScreenPlayApp"


def make_executable(path: Path):
    path.chmod(path.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)


def ensure_tool(url: str, dest: Path) -> Path:
    """Download a linuxdeploy AppImage tool if it is not already present."""
    if dest.exists():
        console.print(f"[green]✔[/] {dest.name} already present.")
        return dest
    dest.parent.mkdir(parents=True, exist_ok=True)
    stream_download(url, str(dest), dest.name)
    make_executable(dest)
    return dest


def deploy_wayland_stack(qt_root: Path, usr: Path, build_dir: Path) -> None:
    """Add the Qt Wayland platform plugin, its client library and LayerShellQt's
    shell-integration plugin to the AppDir.

    CMake's qt_deploy_runtime_dependencies only bundles the xcb platform plugin,
    so without this the wallpaper cannot attach as a wlr-layer-shell surface on a
    Wayland session. Uses patchelf to point the plugins' RUNPATH at the AppDir's
    lib directory; if patchelf is missing, Wayland is skipped (X11/XWayland still
    works)."""
    if shutil.which("patchelf") is None:
        console.print("[yellow]![/] patchelf not found; skipping Wayland support (X11/XWayland still works).")
        return

    def fix_rpath(path: Path):
        execute(f"patchelf --set-rpath '$ORIGIN/../../lib' {path}", print_command=False)

    # linuxdeploy always consolidates runtime libraries into usr/lib (even on
    # distros whose CMake install uses lib64), so target that directory and let
    # the plugins' $ORIGIN/../../lib RUNPATH resolve there in the final image.
    lib_dir = usr / "lib"
    lib_dir.mkdir(parents=True, exist_ok=True)

    # Qt Wayland platform plugin + its client runtime library.
    platforms = usr / "plugins" / "platforms"
    platforms.mkdir(parents=True, exist_ok=True)
    qwayland = qt_root / "plugins" / "platforms" / "libqwayland.so"
    if qwayland.exists():
        dst = platforms / "libqwayland.so"
        shutil.copy2(qwayland, dst)
        fix_rpath(dst)
    else:
        console.print("[yellow]![/] libqwayland.so not found in Qt; Wayland wallpapers may not work.")
    wayland_client = qt_root / "lib" / "libQt6WaylandClient.so.6"
    if wayland_client.exists():
        shutil.copy2(wayland_client, lib_dir / "libQt6WaylandClient.so.6")

    # LayerShellQt's shell-integration plugin (a third-party Qt Wayland plugin,
    # built with the project, so the Qt deploy step does not see it).
    shell_int = usr / "plugins" / "wayland-shell-integration"
    shell_int.mkdir(parents=True, exist_ok=True)
    layer_shell = build_dir / "bin" / "liblayer-shell.so"
    if layer_shell.exists():
        dst = shell_int / "liblayer-shell.so"
        shutil.copy2(layer_shell, dst)
        fix_rpath(dst)
    else:
        console.print("[yellow]![/] liblayer-shell.so not found; Wayland layer-shell wallpaper may not work.")

    # LayerShellQt installs its interface library into lib64; mirror it into lib
    # so the plugin's $ORIGIN/../../lib RUNPATH resolves it.
    lib64_iface = usr / "lib64" / "libLayerShellQtInterface.so.6"
    if lib64_iface.exists():
        shutil.copy2(lib64_iface, lib_dir / "libLayerShellQtInterface.so.6")


def version_string() -> str:
    # On a tagged CI pipeline use the tag verbatim so the AppImage name matches
    # the release zip (ScreenPlay-$CI_COMMIT_TAG-...). Otherwise derive it from
    # the latest git tag.
    tag_env = os.environ.get("CI_COMMIT_TAG")
    if tag_env:
        return tag_env
    tag = get_latest_git_tag()
    semver = parse_semver(tag) if tag else None
    if semver:
        # semver_to_string() prefixes a 'v'; drop it for the file name.
        return semver_to_string(semver).lstrip("v")
    console.print("[yellow]![/] Could not determine version from git tag, using 0.0.0")
    return "0.0.0"


def main() -> int:
    if platform.system() != "Linux":
        console.print("[red]build_appimage.py only runs on Linux.[/]")
        return 1

    parser = argparse.ArgumentParser(description="Build a self-contained ScreenPlay AppImage.")
    parser.add_argument("--preset", default="linux-deploy-release",
                        help="CMake preset to configure/build (default: linux-deploy-release).")
    parser.add_argument("--build-dir", default="Build/Gcc_Release",
                        help="Build directory of the preset (default: Build/Gcc_Release).")
    parser.add_argument("--skip-configure", action="store_true", help="Skip the cmake configure step.")
    parser.add_argument("--skip-build", action="store_true", help="Skip configure + build; only (re)package.")
    parser.add_argument("--no-godot", action="store_true", help="Exclude the Godot wallpaper backend.")
    args = parser.parse_args()

    root = Path(cd_repo_root_path())
    build_dir = (root / args.build_dir).resolve()
    appdir = (root / "Build" / "AppDir").resolve()
    usr = appdir / "usr"
    tools_dir = root / "Build" / "appimage-tools"

    console.print(Panel(f"[bold]Building ScreenPlay AppImage[/]\npreset: {args.preset}\nbuild:  {build_dir}", style="cyan"))

    # 1. Fetch packaging tools.
    linuxdeploy = ensure_tool(LINUXDEPLOY_URL, tools_dir / "linuxdeploy-x86_64.AppImage")
    ensure_tool(LINUXDEPLOY_QT_URL, tools_dir / "linuxdeploy-plugin-qt-x86_64.AppImage")

    # 2. Configure + build.
    if not args.skip_build:
        if not args.skip_configure:
            if execute(f"cmake --preset {args.preset}"):
                console.print("[red]CMake configure failed.[/]")
                return 1
        if execute(f"cmake --build --preset {args.preset}"):
            console.print("[red]Build failed.[/]")
            return 1

    if not build_dir.exists():
        console.print(f"[red]Build directory not found: {build_dir}[/]")
        return 1

    # 3. Install into a clean AppDir/usr. Overriding the prefix makes the Qt
    #    deploy script (see CMake/QtDeploy.cmake) lay Qt libs, QML and plugins
    #    out relative to AppDir/usr/bin.
    if appdir.exists():
        shutil.rmtree(appdir)
    if execute(f"cmake --install {build_dir} --prefix {usr}"):
        console.print("[red]cmake --install failed.[/]")
        return 1

    main_exe = usr / "bin" / MAIN_EXECUTABLE
    if not main_exe.exists():
        console.print(f"[red]Main executable missing after install: {main_exe}[/]")
        return 1

    # 4. Godot wallpaper backend (exported straight into the AppDir bin).
    if not args.no_godot:
        if execute(f"uv run Tools/build_godot.py --build_path {usr / 'bin'} --skip_if_exists"):
            console.print("[yellow]![/] Godot export failed; continuing without the Godot backend.")

    # 5. Drop the Qt TIFF image plugin. It links against libtiff.so.5, which
    #    modern distributions no longer ship (they carry libtiff.so.6), and
    #    ScreenPlay never loads TIFF images. Keeping it would make linuxdeploy
    #    fail on the unresolved dependency for no benefit.
    broken_plugin = usr / "plugins" / "imageformats" / "libqtiff.so"
    if broken_plugin.exists():
        broken_plugin.unlink()
        console.print("[dim]Removed unused Qt TIFF plugin (libtiff.so.5 dependency).[/]")

    # 6. Complete the Wayland stack (Qt wayland platform + LayerShellQt plugin).
    deploy_wayland_stack(Path(defines.QT_BIN_PATH).parent, usr, build_dir)

    # 8. Collect the executables whose shared-library dependencies must be
    #    bundled. Each is passed to linuxdeploy so its ldd closure is copied in.
    extra_executables = []
    for name in ("SPWallpaper", "SPWidget", defines.SCREENPLAYWALLPAPER_GODOT_EXECUTABLE):
        candidate = usr / "bin" / name
        if candidate.exists():
            extra_executables.append(candidate)

    # 9. Pack the AppImage. Qt itself (libs, plugins, QML modules, qt.conf) was
    #    already deployed by CMake's qt_deploy_runtime_dependencies during the
    #    install step, so linuxdeploy only has to gather the remaining non-Qt
    #    system libraries, set up AppRun/desktop/icon and build the image. No
    #    --plugin=qt: it would re-scan Qt and duplicate that work.
    version = version_string()
    env = os.environ.copy()
    env["PATH"] = f"{tools_dir}{os.pathsep}{env.get('PATH', '')}"
    # Let linuxdeploy resolve Qt's own inter-dependencies (e.g. the manually
    # staged libQt6WaylandClient.so.6 needs libQt6Gui.so.6). CMake's Qt deploy
    # lays those libs out under the install libdir, which is usr/lib64 on Fedora
    # but usr/lib on Ubuntu; without both on the search path linuxdeploy aborts
    # on Fedora with "Could not find dependency: libQt6Gui.so.6".
    qt_lib_dirs = [d for d in (usr / "lib", usr / "lib64") if d.is_dir()]
    env["LD_LIBRARY_PATH"] = os.pathsep.join(
        [str(d) for d in qt_lib_dirs] + ([env["LD_LIBRARY_PATH"]] if env.get("LD_LIBRARY_PATH") else [])
    )
    # Avoid FUSE requirements (important in CI/containers).
    env["APPIMAGE_EXTRACT_AND_RUN"] = "1"
    env["OUTPUT"] = f"ScreenPlay-{version}-x86_64.AppImage"

    cmd = [
        str(linuxdeploy),
        f"--appdir={appdir}",
        f"--executable={main_exe}",
        f"--desktop-file={usr / 'share' / 'applications' / (APP_ID + '.desktop')}",
        f"--icon-file={usr / 'share' / 'icons' / 'hicolor' / '512x512' / 'apps' / (APP_ID + '.png')}",
        "--output=appimage",
    ]
    for exe in extra_executables:
        cmd.insert(3, f"--executable={exe}")

    # execute() runs via the shell; pass the env through os.environ so PATH
    # (linuxdeploy tools) and APPIMAGE_EXTRACT_AND_RUN reach the child process.
    os.environ.update(env)
    if execute(" ".join(cmd)):
        console.print("[red]linuxdeploy failed.[/]")
        return 1

    # linuxdeploy writes the image to the working directory; move it into Build/
    # alongside the other release artifacts and write a sha256 checksum next to
    # it (matching the .zip.sha256.txt convention the release job expects).
    produced = root / env["OUTPUT"]
    build_root = root / "Build"
    build_root.mkdir(exist_ok=True)
    final = build_root / env["OUTPUT"]
    if produced.resolve() != final.resolve():
        shutil.move(str(produced), str(final))
    digest = sha256(final)
    final.with_name(final.name + ".sha256.txt").write_text(digest + "\n")

    console.print(Panel(f"[bold green]AppImage created:[/] {final}\n[dim]sha256:[/] {digest}", style="green"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
