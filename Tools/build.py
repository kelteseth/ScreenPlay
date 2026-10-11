#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import platform
import os
import platform
import shutil
import argparse
import time
import zipfile
import defines
import re
import subprocess
import faulthandler
import json
from build_result import BuildResult
from build_config import BuildConfig
from typing import Tuple
from pathlib import Path
import macos_sign
import build_godot
import build_output_parser
from util import sha256, cd_repo_root_path, repo_root_path, zipdir, run, get_vs_env_dict, get_latest_git_tag, parse_semver, semver_to_string, check_universal_binary
from sys import stdout

# Line-buffer stdout so our own print()s stream to the CI log in real time
# instead of sitting in an 8 KB block buffer. Without this, cmake's child-process
# "-- Installing:" lines appear immediately but this script's phase markers
# ("cmake install:", build_duration, "Creating Deploy folder zip file") never
# flush before a hang, making it impossible to tell whether a stall is inside
# `cmake --install` or the zip() step that runs right after it.
stdout.reconfigure(encoding='utf-8', line_buffering=True)

# If any phase wedges, dump a traceback of every thread every 5 minutes so the
# CI log shows exactly where Python is stuck (e.g. zipfile.write() blocked on a
# FIFO/socket) instead of an opaque 90-minute hang. Harmless when nothing hangs.
faulthandler.enable()
faulthandler.dump_traceback_later(300, repeat=True)


def get_preset_info(preset_name, cwd):
    # gitlab.kitware.com/cmake/cmake/-/issues/26968#note_1665033
    result = subprocess.run(['cmake', '--preset', preset_name, '-N', '--log-level=VERBOSE'], 
                          capture_output=True, text=True, cwd=cwd)
    
    if result.returncode != 0:
        raise RuntimeError(f"Failed to get preset info: {result.stderr}")
    
    output = result.stdout
    
    # Parse different sections
    cmake_vars = {}
    env_vars = {}
    
    #print("############ Extract CMAKE variables:\n")
    # Extract CMAKE variables
    cmake_section = re.search(r'Preset CMake variables:\s*\n(.*?)(?:\n\s*\n|\Z)', 
                            output, re.DOTALL)
    if cmake_section:
        for line in cmake_section.group(1).strip().split('\n'):
            if '=' in line:
                key, value = line.split('=', 1)
                cmake_vars[key.strip()] = value.strip().strip('"')
                print(key,value)

    #print("############ Extract environment variables:\n")
    # Extract environment variables
    env_section = re.search(r'Preset environment variables:\s*\n(.*?)(?:\n\s*\n|\Z)', 
                          output, re.DOTALL)
    if env_section:
        for line in env_section.group(1).strip().split('\n'):
            if '=' in line:
                key, value = line.split('=', 1)
                env_vars[key.strip()] = value.strip().strip('"')
                #print(key,value)
    
    return {
        'cmake_variables': cmake_vars,
        'environment_variables': env_vars
    }

def find_preset_binary_dir(preset_name, cwd):
    """Resolve a configure preset's binaryDir by following its include and inherits chain.

    `cmake --preset -N` prints cache variables but not binaryDir, and only the
    release presets mirror it into CMAKE_BINARY_DIR."""
    presets = {}
    pending = [Path(cwd) / "CMakePresets.json"]
    seen = set()
    while pending:
        file = pending.pop().resolve()
        if file in seen or not file.exists():
            continue
        seen.add(file)
        with open(file, encoding="utf-8") as f:
            data = json.load(f)
        for preset in data.get("configurePresets", []):
            presets[preset["name"]] = preset
        pending.extend(file.parent / include for include in data.get("include", []))

    queue = [preset_name]
    while queue:
        preset = presets.get(queue.pop(0))
        if not preset:
            continue
        if "binaryDir" in preset:
            source_dir = Path(cwd).resolve().as_posix()
            return preset["binaryDir"].replace("${sourceDir}", source_dir).replace("${presetName}", preset_name)
        inherits = preset.get("inherits", [])
        queue.extend([inherits] if isinstance(inherits, str) else inherits)
    return None


def clean_build_dir(build_config: BuildConfig):
    build_path = Path(build_config.root_path).joinpath("Build") 
    if build_path.exists():
        print(f"Remove previous build folder: {build_path}")
        shutil.rmtree(str(build_path), ignore_errors=True)


def execute(
    build_config: BuildConfig
) -> BuildResult:
    start_time = time.time()
    # Make sure the script is always started from the same folder
    build_config.root_path = cd_repo_root_path()


    # Sets all platform spesific paths, arguments etc.
    [build_config, build_result] = setup(build_config)

    # Dev presets have no install prefix: incremental build only, no clean,
    # install or zip. Deploy presets (what CI runs) take the full path below.
    if not build_config.install_folder:
        prepare_log_file(build_config)
        return dev_build(build_config, build_result)
    if build_config.targets:
        raise RuntimeError("--target is only supported for dev presets; deploy presets build everything")
    if not build_config.screenplay_version:
        raise RuntimeError("Deploy builds need a SemVer git tag for the version")

    build_result.build = Path(build_config.build_folder)
    build_result.bin = Path(build_config.bin_dir)

    # Make sure to always delete everything first.
    # 3rd party tools like the crashreporter create local
    # temporary files in the build directory.
    clean_build_dir(build_config)
    prepare_log_file(build_config)

    # Runs cmake configure and cmake build
    step_time = time.time()
    build_result = build(build_config, build_result)
    build_duration = time.time() - step_time
    print(f"⏱️ build_duration: {build_duration}s")
    if platform.system() == "Windows":
        copy_vcpkg_libraries(build_config)

    if platform.system() == "Darwin":
        if (build_config.sign_osx):
            print(f"Sign binary at: {build_config.bin_dir}")
            macos_sign.sign(build_config=build_config)

    # Creates a Qt InstallerFrameWork (IFW) installer
    # if build_config.create_installer == "ON":
    #     step_time = time.time()
    #     build_installer(build_config, build_result)
    #     build_installer_duration = time.time() - step_time
    #     print(f"⏱️ build_installer_duration: {build_installer_duration}s")

    #     if platform.system() == "Darwin":
    #         # TODO FIX installer signing
    #         return
    #         if (build_config.sign_osx):
    #             # Base directory
    #             base_dir = Path(build_config.build_folder)

    #             # Paths for the original and new filenames
    #             original_file = base_dir / 'ScreenPlay-Installer-ScreenPlayComponent.dmg'
    #             new_file = base_dir / 'ScreenPlay-Installer.dmg'

    #             # Renaming the file
    #             try:
    #                 original_file.rename(new_file)
    #                 print(f"File renamed successfully to {new_file}")
    #             except OSError as error:
    #                 print(f"Error: {error}")

    #             print(
    #                 f"Sign ScreenPlay-installer.dmg at: {new_file}")
    #             macos_sign.sign_dmg(build_config)

    # Create a zip file of the build
    step_time = time.time()
    build_result = zip(build_config, build_result)
    zip_duration = time.time() - step_time
    print(f"⏱️ zip_duration: {zip_duration}s")

    duration = time.time() - start_time
    print(f"⏱️ Build completed in: {duration}s")

    # Print BuildConfig & BuildResult member for easier debugging
    print("\n🆗 BuildResult:")
    print(' '.join("\n- %s: \t\t%s" %
          item for item in vars(build_result).items()))
    print("\n⚙️ BuildConfig:")
    print(' '.join("\n- %s: \t\t%s" %
          item for item in vars(build_config).items()))

    return build_result


def setup(build_config: BuildConfig) -> Tuple[BuildConfig, BuildResult]:

    # Get preset info
    preset_info = get_preset_info(build_config.preset_name, build_config.root_path)
    cmake_vars = preset_info['cmake_variables']
    env_vars = preset_info['environment_variables']
    
    # FILL BUILD CONFIG from preset info
    # CMake ON/OFF variables
    build_config.create_installer = cmake_vars.get('SCREENPLAY_CREATE_INSTALLER', 'OFF')
    build_config.build_steam = cmake_vars.get('SCREENPLAY_BUILD_STEAM', 'OFF')
    build_config.build_tests = cmake_vars.get('SCREENPLAY_BUILD_TESTS', 'OFF')
    build_config.build_godot = cmake_vars.get('SCREENPLAY_BUILD_GODOT', 'OFF')
    build_config.package = cmake_vars.get('SCREENPLAY_PACKAGE', 'OFF') == 'ON'
    build_config.osx_bundle = cmake_vars.get('SCREENPLAY_OSX_BUNDLE', 'OFF')

    # vcpkg
    build_config.cmake_target_triplet = cmake_vars.get('VCPKG_TARGET_TRIPLET', '')

    # Build configuration, toolchain and paths
    build_config.build_type = cmake_vars.get('CMAKE_BUILD_TYPE', 'Release')
    build_config.build_folder = cmake_vars.get('CMAKE_BINARY_DIR', None)
    build_config.install_folder = cmake_vars.get('CMAKE_INSTALL_PREFIX', None)
    build_config.cmake_toolchain_file = cmake_vars.get('CMAKE_TOOLCHAIN_FILE', '')
    
    build_config.ifw_root_path = defines.QT_TOOLS_PATH
    build_config.qt_path = defines.QT_PATH
    build_config.qt_version = defines.QT_VERSION
    build_config.qt_ifw_version = defines.QT_IFW_VERSION
    build_config.qt_bin_path = defines.QT_BIN_PATH
    
    # Set paths from preset info
    build_config.build_folder = cmake_vars.get('CMAKE_BINARY_DIR') \
        or find_preset_binary_dir(build_config.preset_name, build_config.root_path)
    if not build_config.build_folder:
        raise RuntimeError(f"Could not determine the build folder of preset {build_config.preset_name}")
    build_config.install_folder = cmake_vars.get('CMAKE_INSTALL_PREFIX', None)
    
    # For deploy builds, binaries are in the install prefix
    if build_config.install_folder:
        if platform.system() == "Darwin":
            build_config.bin_dir = Path(build_config.install_folder)
        else:
            build_config.bin_dir = Path(build_config.install_folder).joinpath("bin")
    
    print(build_config)

    if platform.system() == "Windows":
        build_config.executable_file_ending = ".exe"
        env_dict = get_vs_env_dict()
        env_dict["PATH"] = env_dict["PATH"] + \
            ";" + str(Path(build_config.qt_bin_path).resolve()) + \
            ";" + str(build_config.ifw_root_path.resolve())
        os.environ.update(env_dict)


    elif platform.system() == "Linux" or platform.system() == "Darwin":
        build_config.executable_file_ending = ""
    else:
        build_config.executable_file_ending = ".exe"


    
    build_result = BuildResult()
    
    # Set up result paths
    build_result.build = Path(build_config.build_folder)
    if not build_config.install_folder:
        return build_config, build_result
    build_result.install = Path(build_config.install_folder)
    build_result.bin = Path(build_config.bin_dir)
    
    # Distribution artifacts go in install folder
    if platform.system() == "Windows":
        build_result.installer = build_result.install.joinpath("ScreenPlay-Installer.exe")
    elif platform.system() == "Darwin":
        build_result.installer = build_result.install.joinpath("ScreenPlay.dmg")
    elif platform.system() == "Linux":
        build_result.installer = build_result.install.joinpath("ScreenPlay-Installer.run")

    return build_config, build_result


def build(build_config: BuildConfig, build_result: BuildResult) -> BuildResult:
    # Configure
    cmake_configure = f'cmake --preset={build_config.preset_name}'
    print(f"cmake configure: {cmake_configure} at {build_config.root_path}")
    run_logged(cmake_configure, build_config)

    # Build
    cmake_build = f'cmake --build --preset={build_config.preset_name}'
    print(f"cmake build: {cmake_build} at {build_config.root_path}")
    run_logged(cmake_build, build_config)

    # Install (this populates the install folder)
    cmake_install = f'cmake --install {build_config.build_folder}'
    print(f"cmake install: {cmake_install}")
    run_logged(cmake_install, build_config)
    print_diagnostics(build_config)

    return build_result


def run_logged(cmd: str, build_config: BuildConfig):
    """Run cmd; with --log, also append its output to the log file.

    Ninja's "[n/N] Building ..." progress lines go to the log only, so the
    console shows what matters: warnings, errors and phase markers.
    """
    if not build_config.log_file:
        run(cmd, cwd=build_config.root_path)
        return
    with open(build_config.log_file, "a", encoding="utf-8", errors="replace") as log:
        log.write(f"$ {cmd}\n")
        proc = subprocess.Popen(cmd, shell=True, cwd=build_config.root_path, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        for line in proc.stdout:
            log.write(line)
            if not re.match(r"^\[\d+/\d+\] ", line):
                stdout.write(line)
        if proc.wait() != 0:
            raise RuntimeError(f"Failed to execute {cmd}")


def prepare_log_file(build_config: BuildConfig):
    """Resolve --log (bare flag means <build dir>/build.log) and start it empty,
    so the summary only covers this run."""
    if build_config.log_file is None:
        return
    if build_config.log_file == "":
        build_config.log_file = str(Path(build_config.build_folder).joinpath("build.log"))
    log = Path(build_config.log_file)
    log.parent.mkdir(parents=True, exist_ok=True)
    log.unlink(missing_ok=True)


def print_diagnostics(build_config: BuildConfig) -> bool:
    """Print the parsed summary of the log. Returns True when it has errors."""
    if not build_config.log_file or not Path(build_config.log_file).is_file():
        return False
    markdown, has_errors = build_output_parser.summarize(Path(build_config.log_file))
    print()
    print(markdown)
    return has_errors


def dev_build(build_config: BuildConfig, build_result: BuildResult) -> BuildResult:
    """Incremental build of a dev preset: configure only when the build dir has
    no cache yet, build the requested targets, never clean, install or zip."""
    start_time = time.time()
    try:
        if not Path(build_config.build_folder).joinpath("CMakeCache.txt").is_file():
            cmake_configure = f'cmake --preset={build_config.preset_name}'
            print(f"cmake configure: {cmake_configure}")
            run_logged(cmake_configure, build_config)
        cmake_build = f'cmake --build --preset={build_config.preset_name}'
        if build_config.targets:
            cmake_build += " --target " + " ".join(build_config.targets)
        print(f"cmake build: {cmake_build}")
        run_logged(cmake_build, build_config)
    except RuntimeError as error:
        print(f"❌ {error}")
        print_diagnostics(build_config)
        exit(1)
    print_diagnostics(build_config)
    print(f"⏱️ Build completed in: {time.time() - start_time:.1f}s")
    return build_result


def copy_vcpkg_libraries(build_config: BuildConfig):
    # Copy to install folder, not build folder
    if platform.system() == "Windows":
        vcpkg_bin_path = Path(
            f"{build_config.root_path}/../vcpkg/installed/x64-windows/bin").resolve()
        install_bin_path = Path(build_config.install_folder).joinpath("bin")
        
        for file in vcpkg_bin_path.iterdir():
            if file.suffix == ".dll" and file.is_file():
                print("Copy: ", file, install_bin_path)
                shutil.copy2(file, install_bin_path)

def build_installer(build_config: BuildConfig, build_result: BuildResult):
    print("Running cpack at: ", build_result.build)
    run("cpack", cwd=build_result.build)


def zip(build_config: BuildConfig, build_result: BuildResult) -> BuildResult:
    zipName = f"ScreenPlay-{build_config.screenplay_version}-{build_config.cmake_target_triplet}-{build_config.build_type}.zip"
    
    # Create zip in Build folder (parent of Deploy/install folder)
    build_parent = build_result.install.parent
    build_result.build_zip = build_parent.joinpath(zipName)
    print(f"Creating Deploy folder zip file: {build_result.build_zip}")
    
    # Change to Build folder and zip the content
    os.chdir(build_parent)
    with zipfile.ZipFile(zipName, 'w', zipfile.ZIP_DEFLATED) as zipf:
        if platform.system() == "Darwin":
            # On macOS, only zip the .app bundle
            app_bundle = build_result.install / "ScreenPlay.app"
            if app_bundle.exists():
                zipdir(app_bundle, zipf)
            else:
                print(f"Warning: ScreenPlay.app not found at {app_bundle}")
                zipdir(build_result.install, zipf)
        else:
            # On other platforms, zip the entire Deploy directory
            zipdir(build_result.install, zipf)

    # Create hash file in Build folder (next to zip)
    zip_file_path = build_result.build_zip
    build_hash = sha256(str(zip_file_path))
    build_result.build_hash = build_parent.joinpath(zipName + ".sha256.txt")
    print(f"Create sha256 hash: {build_result.build_hash}")
    
    with open(build_result.build_hash, "w") as f:
        f.write(build_hash)

    # Zip installer if needed
    if build_config.create_installer == "ON":
        build_result.installer_zip = build_parent.joinpath(
            build_result.installer.stem + ".zip")
        print(f"Create zip from installer: {build_result.installer_zip}")
        with zipfile.ZipFile(build_result.installer_zip, 'w') as zipf:
            zipf.write(build_result.installer, build_result.installer.name)

    return build_result


if __name__ == "__main__":

    parser = argparse.ArgumentParser(
        description='Build ScreenPlay. Deploy presets (*-deploy-release) wipe Build/, then build, '
                    'install and zip. Dev presets build incrementally and never clean.')
    parser.add_argument('--preset', action="store", dest="preset", required=True,
                        help="Sets the used CMake preset")
    parser.add_argument('--sign_osx', action="store_true", dest="sign_osx", default=False,
                        help="Signs the executable on macOS. This requires a valid Apple Developer ID set up.")
    parser.add_argument('--target', nargs="+", dest="targets", default=[], metavar="TARGET",
                        help="Dev presets only: build just these targets (e.g. ScreenPlayApp tst_timeline)")
    parser.add_argument('--log', nargs="?", const="", default=None, dest="log", metavar="PATH",
                        help="Write cmake output to PATH (default: <build dir>/build.log) and print a parsed "
                             "error/warning summary, also saved as build_diagnostics.md next to it")
    args = parser.parse_args()

    # Only deploy builds need the version; execute() enforces it there.
    screenplay_version = ""
    tag = get_latest_git_tag()
    semver = parse_semver(tag) if tag else None
    if semver:
        print(f"Latest Git tag: {tag}, SemVer: {semver}")
        screenplay_version = semver_to_string(semver)
    else:
        print(f"No SemVer git tag found (latest: {tag})")

    build_config = BuildConfig()
    build_config.screenplay_version = screenplay_version
    build_config.preset_name = args.preset
    build_config.sign_osx = args.sign_osx
    build_config.targets = args.targets
    build_config.log_file = args.log


    execute(build_config)
