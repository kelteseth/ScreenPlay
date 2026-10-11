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

    build_godot(abs_build_path, build_type)


def build_godot(abs_build_path: Path, build_type: str):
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

    # Determine platform-specific export target and library folder
    is_debug = 'debug' in build_type.lower()
    if sys.platform == "win32":
        platform_folder = "Windows-AMD64"
        export_target = "Windows Desktop MSVC Debug" if is_debug else "Windows Desktop MSVC Release"
        lib_extensions = ["*.dll"]
    elif sys.platform == "darwin":
        platform_folder = "macOS-universal"
        export_target = "macOS"
        lib_extensions = ["*.dylib"]
    elif sys.platform == "linux":
        platform_folder = "Linux-x86_64"
        export_target = "Linux"
        lib_extensions = ["*.so"]
    else:
        print(f"❌ Unsupported platform: {sys.platform}")
        sys.exit(1)

    if is_debug:
        export_type = "--export-debug"
    else:
        export_type = "--export-release"

    export_command = f'"{godot_executable}" -v --headless {export_type} "{export_target}" "{screenPlayWallpaperGodot_executable}"'

    print(f"Executing: ", export_command)

    # Godot may return non-zero even on successful export, so we ignore the exit code
    # but verify the output file exists afterwards
    execute(command=export_command, workingDir=project_path, ignore_error=True)

    # Verify the export actually produced output
    if not screenPlayWallpaperGodot_executable.exists():
        print(f"❌ Export failed: {screenPlayWallpaperGodot_executable} was not created")
        print("   Check the Godot output above for errors.")
        sys.exit(1)

    # Copy GDExtension libraries to build directory
    lib_source_folder = project_path / "ScreenPlayGodotWallpaper" / "lib" / platform_folder

    if not lib_source_folder.exists():
        print(f"⚠️ Library folder {lib_source_folder} does not exist, checking for alternative naming...")

        lib_base_folder = project_path / "ScreenPlayGodotWallpaper" / "lib"
        if lib_base_folder.exists():
            available_folders = [f.name for f in lib_base_folder.iterdir() if f.is_dir()]
            print(f"Available library folders: {available_folders}")

            if sys.platform == "win32":
                platform_folder = next((folder for folder in available_folders if "Windows" in folder), platform_folder)
            elif sys.platform == "darwin":
                for candidate in ("macOS", "Darwin"):
                    match = next((folder for folder in available_folders if candidate in folder), None)
                    if match:
                        platform_folder = match
                        break
            elif sys.platform == "linux":
                platform_folder = next((folder for folder in available_folders if "Linux" in folder), platform_folder)

            lib_source_folder = lib_base_folder / platform_folder

    if not lib_source_folder.exists():
        print(f"❌ Error: Library folder {lib_source_folder} does not exist")
        sys.exit(1)

    print(f"📁 Copying libraries from {lib_source_folder} to {abs_build_path}")

    copied_files = []
    for extension in lib_extensions:
        for lib_file in lib_source_folder.glob(extension):
            # Skip temporary files
            if lib_file.name.startswith('~') or lib_file.suffix in ['.tmp', '.ilk']:
                continue

            # Skip debug PDB files in release builds
            if 'release' in build_type and lib_file.suffix == '.pdb':
                continue

            dest_path = abs_build_path / lib_file.name
            print(f"  📄 Copying {lib_file.name}")
            shutil.copy2(lib_file, dest_path)
            copied_files.append(lib_file.name)

    if copied_files:
        print(f"✅ Successfully copied {len(copied_files)} library files: {', '.join(copied_files)}")
    else:
        print(f"⚠️ No library files found to copy from {lib_source_folder}")


if __name__ == "__main__":
    main()
