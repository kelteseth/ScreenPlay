#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import sys
from zipfile import ZipFile
from shutil import which
import platform
import subprocess
import os
import stat
import defines
from shutil import move, rmtree
from util import cd_repo_root_path
from sys import stdout
import tarfile
from defines import FFMPEG_VERSION_MAC, FFMPEG_VERSION_WIN, FFMPEG_VERSION_LINUX
from rich_console import console
from rich.panel import Panel
from download_util import stream_download

stdout.reconfigure(encoding='utf-8')


def download(download_server_base_url, extraction_path, name,
             progress=None, outer_task=None) -> str:
    url = download_server_base_url + name
    dest = os.path.join(extraction_path, name)
    return stream_download(url, dest, name, progress, outer_task)


def extract_zip(extraction_path, path_and_filename):
    console.print(f"[bold cyan]Extracting[/] {path_and_filename}")
    with ZipFile(path_and_filename, "r") as zip_ref:
        zip_ref.extractall(extraction_path)
    os.remove(path_and_filename)
    console.print(f"  [green]Done[/] — removed tmp file")


def find_7z() -> str:
    """Find the 7-Zip executable."""
    # Check PATH first
    sz = which("7z")
    if sz:
        return sz
    # Common Windows install locations
    for candidate in [
        os.path.join(os.environ.get("ProgramFiles", ""), "7-Zip", "7z.exe"),
        os.path.join(os.environ.get("ProgramFiles(x86)", ""), "7-Zip", "7z.exe"),
    ]:
        if os.path.isfile(candidate):
            return candidate
    return ""


def extract_7z_executables(extraction_path, path_and_filename):
    sz = find_7z()
    if not sz:
        raise RuntimeError(
            "7-Zip not found. Install it from https://7-zip.org and ensure "
            "'7z' is on PATH or installed in the default location."
        )

    console.print(f"[bold cyan]Extracting[/] {path_and_filename} with 7-Zip")
    # Extract only .exe files using 7z
    subprocess.run(
        [sz, "e", path_and_filename, "-o" + extraction_path, "*.exe", "-r", "-y"],
        check=True,
    )

    os.remove(path_and_filename)
    console.print(f"  [dim]Removed tmp archive[/]")

    ffplay = os.path.join(extraction_path, "ffplay.exe")
    if os.path.isfile(ffplay):
        os.remove(ffplay)
        console.print(f"  [dim]Removed ffplay.exe[/]")

    for name in ["ffmpeg.exe", "ffprobe.exe"]:
        if os.path.isfile(os.path.join(extraction_path, name)):
            console.print(f"  [green]Extracted[/] {name}")


def extract_zip_executables(extraction_path, path_and_filename):
    files = []
    with ZipFile(path_and_filename, "r") as zipObj:
        for fileName in zipObj.namelist():
            if fileName.endswith(".exe"):
                zipObj.extract(fileName, extraction_path)
                console.print(f"  [green]Extracted[/] {fileName}")
                files.append(fileName)

    for file in files:
        abs_file_path = os.path.join(extraction_path, file)
        move(abs_file_path, extraction_path)
        console.print(f"  [green]Moved[/] {os.path.basename(file)} → {extraction_path}")

    os.remove(path_and_filename)
    console.print(f"  [dim]Removed tmp zip[/]")

    empty_ffmpeg_folder = os.path.join(
        extraction_path, os.path.dirname(os.path.dirname(files[0]))
    )
    ffplay = os.path.join(extraction_path, "ffplay.exe")
    if os.path.isfile(ffplay):
        os.remove(ffplay)
        console.print(f"  [dim]Removed ffplay.exe[/]")
    rmtree(empty_ffmpeg_folder)
    console.print(f"  [dim]Removed empty folder: {empty_ffmpeg_folder}[/]")


def download_prebuild_ffmpeg_mac(extraction_path: str, progress=None, outer_task=None):
    # Download the arm64 and amd64 static builds and merge each tool into one
    # universal binary with lipo, so it runs on Apple Silicon without Rosetta
    # and on Intel Macs.
    base_url = "https://ffmpeg.martin-riedl.de/download/macos/"

    for name in ("ffmpeg", "ffprobe"):
        arch_binaries = []
        for arch, build_id in defines.FFMPEG_BUILD_IDS_MAC.items():
            arch_path = os.path.join(extraction_path, arch)
            os.makedirs(arch_path, exist_ok=True)
            url = f"{base_url}{arch}/{build_id}_{FFMPEG_VERSION_MAC}/"
            zip_path = stream_download(
                url + f"{name}.zip", os.path.join(arch_path, f"{name}.zip"),
                f"{name}.zip ({arch})", progress, outer_task)
            extract_zip(arch_path, zip_path)
            arch_binaries.append(os.path.join(arch_path, name))

        binary_path = os.path.join(extraction_path, name)
        subprocess.run(
            ["lipo", "-create", *arch_binaries, "-output", binary_path],
            check=True,
        )
        # The zip's mode bits aren't preserved consistently across extraction tools.
        os.chmod(binary_path, stat.S_IRWXU | stat.S_IRGRP | stat.S_IXGRP | stat.S_IROTH | stat.S_IXOTH)
        console.print(f"  [green]Created universal[/] {name}")

    for arch in defines.FFMPEG_BUILD_IDS_MAC:
        rmtree(os.path.join(extraction_path, arch))


def download_prebuild_ffmpeg_windows(extraction_path: str, progress=None, outer_task=None):
    base_url = "https://www.gyan.dev/ffmpeg/builds/"
    name = "ffmpeg-release-full.7z"

    extract_7z_executables(extraction_path, download(base_url, extraction_path, name, progress, outer_task))


def download_prebuild_ffmpeg_linux(extraction_path: str, progress=None, outer_task=None):
    # johnvansickle.com static builds are fully self-contained (no external
    # shared libs), which is exactly what we want to bundle into the AppImage.
    base_url = "https://johnvansickle.com/ffmpeg/releases/"
    name = f"ffmpeg-{FFMPEG_VERSION_LINUX}-amd64-static.tar.xz"

    tarball = download(base_url, extraction_path, name, progress, outer_task)

    # The tarball extracts to a single ffmpeg-*-amd64-static/ directory that
    # holds the ffmpeg and ffprobe binaries. Pull just those two out into the
    # extraction path root, matching the Windows/macOS layout.
    with tarfile.open(tarball, "r:xz") as tar:
        for member in tar.getmembers():
            base = os.path.basename(member.name)
            if member.isfile() and base in ("ffmpeg", "ffprobe"):
                member.name = base
                tar.extract(member, extraction_path)
                binary_path = os.path.join(extraction_path, base)
                os.chmod(binary_path, stat.S_IRWXU | stat.S_IRGRP | stat.S_IXGRP | stat.S_IROTH | stat.S_IXOTH)

    # The extracted tarball is large (~40 MB) and no longer needed.
    if os.path.isfile(tarball):
        os.remove(tarball)


def execute(progress=None, outer_task=None) -> bool:
    root_path = cd_repo_root_path()
    extraction_path = os.path.join(root_path, "ThirdParty/ffmpeg")
    ffmpeg_binary_path = os.path.join(extraction_path, "ffmpeg")

    if sys.platform == "win32":
        ffmpeg_binary_path += ".exe"

    if os.path.isfile(ffmpeg_binary_path):
        # A binary for the wrong CPU (e.g. the old x86_64-only macOS build
        # without Rosetta) raises OSError. Treat it like an outdated install.
        try:
            result = subprocess.run(
                [ffmpeg_binary_path, "-version"], capture_output=True, text=True
            )
            stdout_text = result.stdout
        except OSError as e:
            console.print(f"[yellow]![/] Existing FFmpeg can't run ({e}), replacing...")
            stdout_text = ""
        version_line = next(
            (l for l in stdout_text.split("\n") if "ffmpeg version" in l), None
        )
        if version_line:
            installed_version = version_line.split(" ")[2].split("-")[0]
            if sys.platform == "win32" and installed_version == FFMPEG_VERSION_WIN:
                console.print(
                    f"[green]✔[/] FFmpeg [bold]{installed_version}[/] already installed."
                )
                return True
            elif platform.system() == "Darwin" and installed_version == FFMPEG_VERSION_MAC:
                console.print(
                    f"[green]✔[/] FFmpeg [bold]{installed_version}[/] already installed."
                )
                return True
            elif platform.system() == "Linux":
                # The Linux static build is a rolling release, so there is no
                # exact version to match against; any working binary is fine.
                console.print(
                    f"[green]✔[/] FFmpeg [bold]{installed_version}[/] already installed."
                )
                return True
            else:
                console.print(
                    f"[yellow]![/] Found FFmpeg {installed_version}, updating..."
                )

    try:
        if os.path.exists(extraction_path):
            rmtree(extraction_path)
            console.print(f"[dim]Removed existing directory: {extraction_path}[/]")
    except Exception as e:
        console.print(f"[red]Error removing directory:[/] {e}")
        return False

    os.makedirs(extraction_path)

    if platform.system() == "Windows":
        download_prebuild_ffmpeg_windows(extraction_path, progress, outer_task)
    elif platform.system() == "Darwin":
        download_prebuild_ffmpeg_mac(extraction_path, progress, outer_task)
    elif platform.system() == "Linux":
        download_prebuild_ffmpeg_linux(extraction_path, progress, outer_task)

    console.print(Panel("[bold green]FFmpeg setup complete![/]", style="green"))
    return True


if __name__ == "__main__":
    execute()
