#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import sys
from pathlib import Path
from sys import stdout
import os

stdout.reconfigure(encoding='utf-8')

# Defined by Qt
if sys.platform == "win32":
    OS = "windows"
    QT_PLATFORM = "msvc2022_64"
elif sys.platform == "darwin":
    OS = "mac"
    QT_PLATFORM = "macos"
elif sys.platform == "linux":
    OS = "linux"
    QT_PLATFORM = "gcc_64"

REPO_PATH =  Path(__file__, "../../").resolve()
THIRDPATH_PATH =  Path(REPO_PATH, "ThirdParty").resolve()
QT_PATH = path = Path(REPO_PATH, "../aqt").resolve()
QT_VERSION = "6.12.0"
# Since Qt 6.12, WebEngine is versioned separately and must be requested as qtwebengine@<version>.
QT_WEBENGINE_VERSION = "6.140.0"
QT_BIN_PATH = QT_PATH.joinpath(f"{QT_VERSION}/{QT_PLATFORM}/bin")
# Qt source modules for debugging - excludes qtwebengine which pulls chromium
QT6_SOURCE_MODULES = [
    "qtbase",
    "qtdeclarative",
    "qt3d",
    "qtquick3d",
    "qtconnectivity",
    "qt5compat",
    "qtimageformats",
    "qtmultimedia",
    "qtshadertools",
    "qtwebchannel",
    "qtwebsockets",
    "qtwebview",
    "qtpositioning"
]
QT_TOOLS_PATH = QT_PATH.joinpath("Tools/")
QT_IFW_VERSION = "4.8.1"
# 25.09.2026 https://gitlab.com/kelteseth/screenplay-vcpkg (fork of microsoft/vcpkg
# master + godot-cpp GODOTCPP_TARGET fix, see godot-cpp#1882) :
VCPKG_VERSION = "f23747753b5e71e7cbd438bb2b219c0145be1ffd"
VCPKG_BASE_PACKAGES =  [
        "curl",
        "openssl",
        "libarchive",
        "fmt",
        "catch2",
        "libxml2",
        "paho-mqtt",
        "baresip-libre",
        "speexdsp"
    ]
PYTHON_EXECUTABLE = "python" if sys.platform == "win32" else "python3"
# macOS uses the ffmpeg.martin-riedl.de static builds, which exist for arm64 and
# amd64. Both are merged with lipo into one universal binary, matching the
# arm64;x86_64 app build. The build ids pin the exact download per arch.
FFMPEG_VERSION_MAC = "9.0.2"
FFMPEG_BUILD_IDS_MAC = {"arm64": "1789931890", "amd64": "1789931006"}
FFMPEG_VERSION_WIN = "8.1.1"
# Linux uses the johnvansickle.com "release" static build (self-contained, no
# extra shared libs) so it can be bundled into the AppImage. The build is a
# rolling "latest stable" tarball, so we do not pin an exact version here.
FFMPEG_VERSION_LINUX = "release"
# None stable version omit patch: 4.3-rc2 or 4.5 stable
GODOT_VERSION = "4.7.2"
GODOT_RELEASE_TYPE = "stable"
GODOT_DOWNLOAD_SERVER = "https://github.com/godotengine/godot-builds/releases/download"
if sys.platform == "win32":
    SCREENPLAYWALLPAPER_GODOT_EXECUTABLE = "ScreenPlayWallpaperGodot.exe"
    GODOT_EDITOR_EXECUTABLE = f"Godot_v{GODOT_VERSION}-{GODOT_RELEASE_TYPE}_win64.exe"
    GODOT_EDITOR_DOWNLOAD_NAME = GODOT_EDITOR_EXECUTABLE  + ".zip"
    GODOT_TEMPLATES_PATH = os.path.join(os.getenv(
        'APPDATA'), f"Godot/export_templates/{GODOT_VERSION}.{GODOT_RELEASE_TYPE}")
elif sys.platform == "darwin":
    SCREENPLAYWALLPAPER_GODOT_EXECUTABLE = "ScreenPlayWallpaperGodot.app"
    # Godot_v4.2-beta6_macos.universal.zip 
    GODOT_EDITOR_EXECUTABLE = "Godot.app"
    GODOT_EDITOR_DOWNLOAD_NAME =  f"Godot_v{GODOT_VERSION}-{GODOT_RELEASE_TYPE}_macos.universal.zip"
    GODOT_TEMPLATES_PATH = os.path.join(
        Path.home(), f"Library/Application Support/Godot/export_templates/{GODOT_VERSION}.{GODOT_RELEASE_TYPE}")
elif sys.platform == "linux":
    SCREENPLAYWALLPAPER_GODOT_EXECUTABLE = "ScreenPlayWallpaperGodot"
    # Godot_v4.2-beta6_linux.x86_64
    GODOT_EDITOR_EXECUTABLE = f"Godot_v{GODOT_VERSION}-{GODOT_RELEASE_TYPE}_linux.x86_64"
    GODOT_EDITOR_DOWNLOAD_NAME = GODOT_EDITOR_EXECUTABLE + ".zip"
    # /home/eli/.local/share/godot/export_templates/
    GODOT_TEMPLATES_PATH = os.path.join(
        Path.home(), f".local/share/godot/export_templates/{GODOT_VERSION}.{GODOT_RELEASE_TYPE}")

