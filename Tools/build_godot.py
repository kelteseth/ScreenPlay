#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import os
import re
import util
import shutil
import defines
import sys
from pathlib import Path
from execute_util import execute
import argparse
import subprocess
import tempfile


def detect_preset_from_path(abs_build_path: Path) -> str:
    """Auto-detect the CMake build preset from the build path components."""
    path_lower = str(abs_build_path).lower()

    if sys.platform == "darwin":
        if "deploy" in path_lower or "install" in path_lower:
            return "mac-deploy-release"
        if "relwithdebinfo" in path_lower:
            return "mac-clang-relwithdebinfo"
        if "release" in path_lower:
            return "mac-clang-release"
        return "mac-clang-debug"
    elif sys.platform == "win32":
        if "deploy" in path_lower:
            return "windows-deploy-release"
        if "clang" in path_lower:
            if "release" in path_lower:
                return "windows-clang-release"
            return "windows-clang-debug"
        # default MSVC
        if "relwithdebinfo" in path_lower:
            return "windows-msvc-relwithdebinfo"
        if "release" in path_lower:
            return "windows-msvc-release"
        return "windows-msvc-debug"
    elif sys.platform == "linux":
        if "deploy" in path_lower:
            return "linux-deploy-release"
        if "clang" in path_lower:
            if "relwithdebinfo" in path_lower:
                return "linux-clang-relwithdebinfo"
            if "release" in path_lower:
                return "linux-clang-release"
            return "linux-clang-debug"
        # default GCC
        if "relwithdebinfo" in path_lower:
            return "linux-gcc-relwithdebinfo"
        if "release" in path_lower:
            return "linux-gcc-release"
        return "linux-gcc-debug"
    return ""


def detect_build_type_from_path(abs_build_path: Path) -> str:
    """Guess debug or release from the build path when CMake did not pass it.

    Checks every path component, not just the last one, because on macOS the
    path ends in .../ScreenPlay.app/Contents/MacOS. Only a whole "debug" word
    counts (Clang_Debug, MSVC-Debug), so RelWithDebInfo stays release - its
    GDExtension has no "d" postfix and is built against template_release.
    """
    for part in abs_build_path.parts:
        if re.search(r"(^|[_\-.])debug($|[_\-.])", part, re.IGNORECASE):
            return "debug"
    return "release"


def build_godot_extension(preset: str):
    """Build the ScreenPlayGodotWallpaper CMake target using presets."""
    root_path = util.repo_root_path()
    target = "ScreenPlayGodotWallpaper"

    print(f"🔨 Building {target} with preset '{preset}'")
    cmd = f'cmake --build --preset={preset} --target {target}'
    print(f"  Executing: {cmd}")

    result = subprocess.run(cmd, shell=True, cwd=root_path)
    if result.returncode != 0:
        print(f"❌ CMake build of {target} failed (exit code {result.returncode})")
        sys.exit(1)

    print(f"✅ {target} built successfully")


def main():
    parser = argparse.ArgumentParser(description='Build SP to the bin build folder: D:/Backup/Code/Qt/build_ScreenPlay_Qt_6.12.0_MSVC_Debug/bin')
    parser.add_argument('--build_path', dest="build_path", type=str, help='Build folder')
    parser.add_argument('--skip_if_exists', dest="skip_if_exists", default=False, action="store_true", help='Skips the build if the exported executable already exists. Used for faster CMake configure')
    parser.add_argument('--skip_extension_build', dest="skip_extension_build", default=False, action="store_true", help='Skip rebuilding the GDExtension via CMake before exporting. Use when invoking from inside a CMake build to avoid recursion.')
    parser.add_argument('--preset', dest="preset", type=str, default="", help='CMake build preset to use for building the GDExtension before export. Auto-detected from --build_path if not specified.')
    parser.add_argument('--project_path', dest="project_path", type=str, default="", help='Folder the Godot project is copied to and exported from. Defaults to <build root>/GodotProject.')
    parser.add_argument('--build_type', dest="build_type", choices=["debug", "release"], default="", help='Export type. CMake passes this from the build config. Auto-detected from --build_path if not specified.')

    args = parser.parse_args()

    if not args.build_path:
        print("ERROR: Please specify the build folder")
        print("py build_godot.py --build_path D:/Backup/Code/Qt/build_ScreenPlay_Qt_6.12.0_MSVC_Debug/bin/")
        sys.exit(1)

    abs_build_path = Path(args.build_path)
    if not abs_build_path.is_absolute():
        abs_build_path = Path.cwd() / abs_build_path
    abs_build_path = abs_build_path.resolve()

    if args.skip_if_exists:
        screenPlayWallpaperGodot_executable = abs_build_path / defines.SCREENPLAYWALLPAPER_GODOT_EXECUTABLE
        if screenPlayWallpaperGodot_executable.exists():
            print(f"Skipping build, because {defines.SCREENPLAYWALLPAPER_GODOT_EXECUTABLE} exists")
            sys.exit(0)

    build_type = args.build_type if args.build_type else detect_build_type_from_path(abs_build_path)

    # Build the GDExtension native library before exporting the Godot project.
    # This ensures the dylib/dll/so is up-to-date when Godot bakes it into
    # the exported .app / .exe / binary.
    # When called from inside a CMake build (--skip_if_exists or
    # --skip_extension_build), skip the extension build — CMake just built it,
    # and re-invoking cmake here would trigger the post-build command again,
    # causing infinite recursion.
    if not args.skip_if_exists and not args.skip_extension_build:
        preset = args.preset if args.preset else detect_preset_from_path(abs_build_path)
        if preset:
            build_godot_extension(preset)
        else:
            print("⚠️ Could not detect CMake preset, skipping GDExtension build. "
                  "Pass --preset explicitly if needed.")

    stage_path = Path(args.project_path).resolve() if args.project_path else default_stage_path(abs_build_path)
    build_godot(abs_build_path, build_type, stage_path)


def build_godot(abs_build_path: Path, build_type: str, stage_path: Path):
    project_path = Path(util.repo_root_path(), "ScreenPlayWallpaper/Godot/ScreenPlayGodot").resolve()
    godot_executable = Path(defines.THIRDPATH_PATH, "Godot", defines.GODOT_EDITOR_EXECUTABLE)
    if sys.platform == "darwin":
        godot_executable = godot_executable / "Contents" / "MacOS" / "Godot"

    # Validate Godot editor exists
    if not godot_executable.exists():
        print(f"❌ Godot editor not found at: {godot_executable}")
        print("   Run 'uv run Tools/setup.py' to download it.")
        sys.exit(1)

    # Validate export templates are installed
    templates_path = Path(defines.GODOT_TEMPLATES_PATH)
    if not templates_path.exists():
        print(f"❌ Godot export templates not found at: {templates_path}")
        print(f"   Install export templates for Godot {defines.GODOT_VERSION}-{defines.GODOT_RELEASE_TYPE}")
        print("   See: https://docs.godotengine.org/en/stable/tutorials/export/exporting_projects.html")
        sys.exit(1)

    screenPlayWallpaperGodot_executable = (abs_build_path / defines.SCREENPLAYWALLPAPER_GODOT_EXECUTABLE).resolve()

    is_debug = 'debug' in build_type.lower()
    if sys.platform == "win32":
        platform_folder = "Windows-AMD64"
        export_target = "Windows Desktop MSVC Debug" if is_debug else "Windows Desktop MSVC Release"
        lib_prefix, lib_suffix = "", ".dll"
    elif sys.platform == "darwin":
        platform_folder = "macOS-universal"
        export_target = "macOS"
        lib_prefix, lib_suffix = "lib", ".dylib"
    elif sys.platform == "linux":
        platform_folder = "Linux-x86_64"
        export_target = "Linux"
        lib_prefix, lib_suffix = "lib", ".so"
    else:
        print(f"❌ Unsupported platform: {sys.platform}")
        sys.exit(1)

    # CMake copies the built extension next to the app; the .gdextension file
    # looks for it under the project's lib/<platform> folder.
    extension_lib = abs_build_path / f"{lib_prefix}ScreenPlayGodotWallpaper{'d' if is_debug else ''}{lib_suffix}"
    if not extension_lib.exists():
        print(f"❌ {extension_lib} not found. Build the ScreenPlayGodotWallpaper target first.")
        sys.exit(1)

    stage_godot_project(project_path, stage_path)
    lib_folder = stage_path / "ScreenPlayGodotWallpaper" / "lib" / platform_folder
    lib_folder.mkdir(parents=True, exist_ok=True)
    # The headless editor that runs the export loads the extension through its
    # debug entry, the export packs the one matching its template. Stage the
    # library under both names so a release build does not need a debug one.
    for suffix in ("", "d"):
        staged_name = f"{lib_prefix}ScreenPlayGodotWallpaper{suffix}{lib_suffix}"
        print(f"  📄 Staging {extension_lib.name} as {staged_name}")
        shutil.copy2(extension_lib, lib_folder / staged_name)

    export_type = "--export-debug" if is_debug else "--export-release"
    export_command = f'"{godot_executable}" -v --headless {export_type} "{export_target}" "{screenPlayWallpaperGodot_executable}"'

    print(f"Executing: ", export_command)

    # Godot may return non-zero even on successful export, so we ignore the exit code
    # but verify the output file exists afterwards
    execute(command=export_command, workingDir=stage_path, ignore_error=True)

    if not screenPlayWallpaperGodot_executable.exists():
        print(f"❌ Export failed: {screenPlayWallpaperGodot_executable} was not created")
        print("   Check the Godot output above for errors.")
        sys.exit(1)


def stage_godot_project(project_path: Path, stage_path: Path):
    """Mirror the Godot project into the build tree and export from there.

    Godot writes its import cache (.godot/) into the project, and the extension
    must sit inside it too. Keeping both in the build tree means deleting the
    build folder leaves nothing stale behind in the source tree.
    """
    print(f"📁 Staging Godot project in {stage_path}")
    stage_path.mkdir(parents=True, exist_ok=True)
    # .godot is only a cache, keep it so re-exports skip the import step.
    for entry in stage_path.iterdir():
        if entry.name == ".godot":
            continue
        if entry.is_dir():
            shutil.rmtree(entry)
        else:
            entry.unlink()
    shutil.copytree(project_path, stage_path, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns(".godot", "lib"))


def default_stage_path(abs_build_path: Path) -> Path:
    """<cmake build root>/GodotProject, or a temp folder outside a build tree (AppImage)."""
    for folder in (abs_build_path, *abs_build_path.parents):
        if (folder / "CMakeCache.txt").exists():
            return folder / "GodotProject"
    return Path(tempfile.mkdtemp(prefix="ScreenPlayGodot_"))

if __name__ == "__main__":
    main()
