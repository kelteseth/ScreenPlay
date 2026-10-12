#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
from platform import system
from pathlib import Path
from execute_util import execute
import download_ffmpeg
import defines
import argparse
import util
import macos_make_universal
import json
import hashlib
import shutil
import setup_godot
from sys import stdout

from rich.panel import Panel
from rich_console import console

stdout.reconfigure(encoding='utf-8')


class commands_list():
    def __init__(self):
        self.commands = []

    def add(self, command, cwd=".", ignore_error=False, use_shell=True, print_command=True):
        self.commands.append({
            "command": command,
            "cwd": cwd,
            "ignore_error": ignore_error,
            "use_shell": use_shell,
            "print_command": print_command
        })

    def get_commands(self):
        return self.commands

    def execute_commands(self):
        '''
        This function execute all commands added to the list.
        '''
        for command in self.commands:
            if isinstance(command["command"], str):
                execute(command["command"], command["cwd"], command["ignore_error"],
                        command["use_shell"], command["print_command"])
            else:
                command["command"]()


# Marker file written into the installed Qt folder after a successful aqt run.
# It records (a) what we asked aqt for and (b) a size+BLAKE2b hash of every DLL/exe
# in the install. The next setup run compares both against the on-disk files, so a
# pinned Qt is only refetched when the request changes or the bytes no longer match
# (partial, corrupt, or tampered install) — never merely because time passed.
QT_INSTALL_MARKER = ".screenplay_qt_install.json"


def qt_module_set(skip_debug_symbols: bool = False) -> list[str]:
    """The full aqt module list this repo installs: the shared base plus the
    per-OS extras. Sorted so it can be compared against the install marker.

    skip_debug_symbols drops debug_info. Nothing we build or ship reads Qt's own
    debug symbols — Sentry only ever gets ScreenPlay's .pdb/.debug files out of
    Build/ — but on Linux they are ~1.2 GB compressed and several GB unpacked,
    five times the size of the release archives. That is what fills the CI
    runner disks, so CI passes --no-debug-symbols."""
    modules = [
        "qt3d", "qtquick3d", "qtconnectivity", "qt5compat", "qtimageformats",
        "qtmultimedia", "qtshadertools", "qtwebchannel",
        f"qtwebengine@{defines.QT_WEBENGINE_VERSION}",
        "qtwebsockets", "qtwebview", "qtpositioning",
    ]
    debug_info = [] if skip_debug_symbols else ["debug_info"]
    if system() == "Windows":
        modules += ["qtactiveqt"] + debug_info
    elif system() == "Linux":
        modules += ["qtwaylandcompositor"] + debug_info
    return sorted(modules)


def qt_source_modules(skip_debug_symbols: bool = False) -> list[str]:
    """Qt sources for step-through debugging. They are only ever read alongside
    the debug symbols, so --no-debug-symbols skips the download too."""
    return [] if skip_debug_symbols else sorted(defines.QT6_SOURCE_MODULES)


def qt_request_shortfall(installed: dict, wanted: dict) -> str:
    """What the installed Qt is missing relative to what we are asking for, or ""
    when it already covers the request.

    Deliberately a subset test rather than equality. An install that carries the
    debug symbols and sources still satisfies a --no-debug-symbols run, and
    throwing it away to fetch a smaller copy of the same Qt wastes a multi-GB
    download on the persistent macOS and Windows runners. Only a different Qt, a
    different platform, or a genuinely absent module is worth a refetch."""
    installed = installed or {}
    for key, label in (("version", "Qt version"), ("platform", "platform")):
        if installed.get(key) != wanted[key]:
            return f"{label} changed ({installed.get(key)} → {wanted[key]})"
    for key, label in (("modules", "modules"), ("sources", "sources")):
        missing = sorted(set(wanted[key]) - set(installed.get(key) or []))
        if missing:
            return f"missing {label}: {', '.join(missing)}"
    return ""


def qt_request_signature(skip_debug_symbols: bool = False) -> dict:
    """What we asked aqt for, recorded in the install marker. Compared against a
    later request by qt_request_shortfall(), which decides whether what is on disk
    still covers it."""
    return {
        "version": defines.QT_VERSION,
        "platform": defines.QT_PLATFORM,
        "modules": qt_module_set(skip_debug_symbols),
        "sources": qt_source_modules(skip_debug_symbols),
    }


def blake2b_file(path: Path, chunk: int = 1024 * 1024) -> str:
    """BLAKE2b digest of a file. BLAKE2b ships in hashlib (no extra dependency) and
    is fast; a 128-bit digest is ample for integrity. Swap in blake3 if that package
    is ever added and the extra speed is wanted."""
    digest = hashlib.blake2b(digest_size=16)
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(chunk), b""):
            digest.update(block)
    return digest.hexdigest()


def qt_binary_patterns() -> tuple[str, ...]:
    """Globs matching the runtime binaries of an install on this OS. The dll/exe
    patterns match nothing on Linux/macOS, which used to leave the marker file list
    empty and the integrity check vacuous there — exactly where a half-finished
    install (a full disk, an aborted run) needs catching. macOS framework binaries
    carry no extension and stay out of the manifest; the plugin and qml .dylibs
    that are covered are signal enough to spot a truncated install."""
    if system() == "Windows":
        return ("*.dll", "*.exe")
    # "*.so*" also covers the versioned soname chain (libQt6Core.so.6.12.0).
    return ("*.so*", "*.dylib")


def qt_has_binaries(qt_path: Path) -> bool:
    """Whether the install holds any file the manifest would have recorded."""
    return any(next(qt_path.rglob(pattern), None) is not None
               for pattern in qt_binary_patterns())


def qt_content_manifest(qt_path: Path) -> dict:
    """{relpath: {size, blake2b}} for every binary under the install — the runtime
    libraries and executables (bin/, lib/, plugins/, qml/). Keyed by POSIX relative
    path so the marker is stable across machines."""
    manifest = {}
    for pattern in qt_binary_patterns():
        for binary in qt_path.rglob(pattern):
            if not binary.is_file() or binary.is_symlink():
                continue
            manifest[binary.relative_to(qt_path).as_posix()] = {
                "size": binary.stat().st_size,
                "blake2b": blake2b_file(binary),
            }
    return manifest


def run_aqt(what: str, command: str):
    """Run one aqt command and stop the whole setup if it fails.

    execute() returns the exit code on failure and None on success. Ignoring that
    return value is how a failed install-qt used to go unnoticed: aqt reported
    "Insufficient disk space to complete installation.", setup.py carried straight
    on to install-src, and that second run wedged on the now-full disk until the
    CI job hit its timeout hours later. Fail on the first error instead."""
    if execute(command):
        raise RuntimeError(
            f"aqt {what} failed. If the log above mentions disk space, the machine "
            "ran out of room — see setup.py --no-debug-symbols.")


def download(aqt_path: Path, qt_platform: str, skip_debug_symbols: bool = False):
    """Fetch Qt with aqt, and leave nothing behind if that fails.

    aqt does not clean up after itself. The run that died on the macOS framework
    symlinks left a QtWebEngineCore.framework whose CMake config was present and
    whose binary was not, and the next job configured against that wreck and failed
    with "the imported target Qt6::WebEngineCore references a file that does not
    exist". A tree from a failed install is not usable, so it does not survive."""
    try:
        install_qt(aqt_path, qt_platform, skip_debug_symbols)
    # BaseException: a Ctrl-C or CI timeout leaves the same half-extracted tree,
    # and a later run would adopt it as complete.
    except BaseException:
        console.print("[yellow]aqt failed — removing the incomplete install so the "
                      "next run starts from a clean tree.[/]")
        remove_installed_qt(aqt_path.joinpath(defines.QT_VERSION))
        raise


def install_qt(aqt_path: Path, qt_platform: str, skip_debug_symbols: bool = False):
    os = {"Windows": "windows", "Darwin": "mac", "Linux": "linux"}[system()]

    qt_packages = " ".join(qt_module_set(skip_debug_symbols))
    console.print(f"Downloading: {qt_packages} to {aqt_path}")
    run_aqt("install-qt", f"{defines.PYTHON_EXECUTABLE} -m aqt install-qt -O  {aqt_path} {os} desktop {defines.QT_VERSION} {qt_platform} -m {qt_packages}")

    source_modules = " ".join(qt_source_modules(skip_debug_symbols))
    if source_modules:
        console.print(f"Downloading Qt {defines.QT_VERSION} sources for debugging: {source_modules}")
        run_aqt("install-src", f"{defines.PYTHON_EXECUTABLE} -m aqt install-src -O {aqt_path} {os} desktop {defines.QT_VERSION} --archives {source_modules}")
    else:
        console.print("[dim]Skipping Qt debug symbols and sources.[/]")

    tools = ["tools_ifw"]
    for tool in tools:
        run_aqt(
            f"install-tool {tool}",
            f"{defines.PYTHON_EXECUTABLE} -m aqt install-tool -O {aqt_path} {os} desktop {tool}")

    # Record what we just installed so subsequent runs can skip redownloading.
    write_qt_marker(aqt_path.joinpath(defines.QT_VERSION, defines.QT_PLATFORM),
                    skip_debug_symbols)


def is_qt_installation_complete(qt_path: Path) -> bool:
    """Check whether an aqt installation is complete by verifying qmake exists.
    aqt writes no completion marker, but qmake is always present in a finished install."""
    qmake = qt_path / "bin" / ("qmake.exe" if system() == "Windows" else "qmake")
    return qmake.is_file()


def write_qt_marker(qt_path: Path, skip_debug_symbols: bool = False):
    console.print("  [dim]Hashing installed Qt binaries for the install marker…[/]")
    marker = {"request": qt_request_signature(skip_debug_symbols),
              "files": qt_content_manifest(qt_path)}
    try:
        (qt_path / QT_INSTALL_MARKER).write_text(
            json.dumps(marker, indent=2), encoding="utf-8")
    except OSError as error:
        console.print(f"[yellow]Could not write Qt install marker:[/] {error}")


def read_qt_marker(qt_path: Path):
    try:
        return json.loads((qt_path / QT_INSTALL_MARKER).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


def qt_marker_status(qt_path: Path, verify_hashes: bool = False,
                     skip_debug_symbols: bool = False) -> tuple[str, str]:
    """Compare the on-disk install against its marker.
    Returns one of: ('missing', ''), ('stale', reason), ('corrupt', reason),
    ('ok', ''). The routine check is presence+size (instant); pass
    verify_hashes=True (setup.py --verify-qt) to also re-hash every binary."""
    marker = read_qt_marker(qt_path)
    if marker is None:
        return ("missing", "")
    shortfall = qt_request_shortfall(marker.get("request"),
                                     qt_request_signature(skip_debug_symbols))
    if shortfall:
        return ("stale", shortfall)

    stored = marker.get("files", {})
    if not stored and qt_has_binaries(qt_path):
        # Markers written before qt_binary_patterns() covered .so/.dylib recorded no
        # files at all on Linux and macOS, so the loop below had nothing to compare
        # and blessed whatever was on disk — including the half-extracted Qt that a
        # crashed aqt run leaves behind. A marker that cannot verify anything is not
        # a passing one. Costs one clean refetch per machine, once.
        return ("corrupt", "install marker predates the binary manifest")

    for rel, meta in stored.items():
        binary = qt_path / rel
        if not binary.is_file():
            return ("corrupt", f"missing {rel}")
        if binary.stat().st_size != meta.get("size"):
            return ("corrupt", f"size changed for {rel}")
    if verify_hashes:
        console.print("  [dim]Verifying Qt binary hashes…[/]")
        for rel, meta in stored.items():
            if blake2b_file(qt_path / rel) != meta.get("blake2b"):
                return ("corrupt", f"hash mismatch for {rel}")
    return ("ok", "")


def remove_installed_qt(qt_base_path: Path):
    """Delete the installed Qt so the refetch extracts into a clean tree.

    aqt is not idempotent. Re-running install-qt over an existing install makes
    py7zr call symlink_to() on symlinks that are already on disk, and it dies with
    FileExistsError on the first macOS framework it meets:
        [Errno 17] File exists: 'Versions/Current/QtWebEngineCore'
    We only get here having already decided to refetch, and everything under
    <repo>/../aqt/<version>/ is a download cache setup.py owns and is about to
    refill, so removing it costs nothing but the download."""
    for path in (qt_base_path / defines.QT_PLATFORM, qt_base_path / "Src"):
        if path.exists():
            console.print(f"  [dim]Removing {path}…[/]")
            shutil.rmtree(path, ignore_errors=True)


def setup_qt(verify_hashes: bool = False, skip_debug_symbols: bool = False):
    aqt_path = defines.QT_PATH
    console.print(f"Setup Qt via aqt at {aqt_path}")

    if system() == "Windows":
        qt_platform = "win64_msvc2022_64"
    elif system() == "Darwin":
        qt_platform = "clang_64"
    elif system() == "Linux":
        qt_platform = "linux_gcc_64"

    # NOTE: qt_platform is aqt's download architecture id (e.g. win64_msvc2022_64);
    # aqt installs it into a differently named folder (defines.QT_PLATFORM, e.g.
    # msvc2022_64). Use the install-folder name to detect an existing install.
    qt_base_path = aqt_path.joinpath(defines.QT_VERSION).resolve()
    qt_path = qt_base_path.joinpath(defines.QT_PLATFORM).resolve()

    if not qt_path.exists():
        console.print(f"[yellow]Qt path not found, downloading…[/]")
        download(aqt_path, qt_platform, skip_debug_symbols)
        return
    if not is_qt_installation_complete(qt_path):
        console.print(f"[yellow]Qt installation appears incomplete (qmake missing), re-downloading…[/]")
        remove_installed_qt(qt_base_path)
        download(aqt_path, qt_platform, skip_debug_symbols)
        return

    status, reason = qt_marker_status(qt_path, verify_hashes=verify_hashes,
                                      skip_debug_symbols=skip_debug_symbols)
    if status == "ok":
        how = "binary hashes verified" if verify_hashes else "size check"
        console.print(f"[green]✔[/] Qt {defines.QT_VERSION} is up to date ({how}).")
    elif status == "missing":
        # A complete install from before markers existed: adopt it by recording its
        # current file hashes instead of redownloading a pinned version we have.
        console.print(f"[green]✔[/] Qt {defines.QT_VERSION} found; writing install marker.")
        write_qt_marker(qt_path, skip_debug_symbols)
    else:  # "stale" or "corrupt"
        console.print(f"[yellow]Qt install needs refresh ({reason}), re-downloading…[/]")
        remove_installed_qt(qt_base_path)
        download(aqt_path, qt_platform, skip_debug_symbols)


def run_step(step_num: int, total_steps: int, label: str, fn):
    """Print a numbered rule then run fn()."""
    console.rule(f"[dim]{step_num}/{total_steps}[/]  [bold]{label}[/]")
    result = fn()
    if isinstance(result, int) and result != 0:
        raise RuntimeError(f"Step '{label}' failed with exit code {result}")


def main():
    parser = argparse.ArgumentParser(
        description='Build and Package ScreenPlay')
    parser.add_argument('--skip-aqt', action="store_true", dest="skip_aqt",
                        help="Downloads needed Qt binaries Windows")
    parser.add_argument('--no-debug-symbols', action="store_true",
                        dest="no_debug_symbols",
                        help="Install Qt without its debug symbols or sources. "
                             "Saves several GB of disk; use on CI and low-disk "
                             "machines")
    parser.add_argument('--verify-qt', action="store_true", dest="verify_qt",
                        help="Re-hash (BLAKE2b) every installed Qt binary against the "
                             "install marker instead of the fast size+presence check")
    parser.add_argument('--toolchain-only', action="store_true", dest="toolchain_only",
                        help="Only build the vcpkg packages and install Qt, skipping "
                             "Godot and FFmpeg. What the Linux CI images bake in")
    args = parser.parse_args()

    root_path = Path(util.cd_repo_root_path())
    project_source_parent_path = root_path.joinpath("../").resolve()
    vcpkg_path = project_source_parent_path.joinpath("vcpkg").resolve()
    vcpkg_packages_list = defines.VCPKG_BASE_PACKAGES

    if system() == "Windows":
        vcpkg_command = "vcpkg.exe"
        vcpkg_packages_list.append("infoware[d3d]")
        vcpkg_packages_list.append("sentry-native[transport]")
        platform_command = commands_list()
        platform_command.add("bootstrap-vcpkg.bat", vcpkg_path, False)
        vcpkg_triplet = ["x64-windows"]
    elif system() == "Darwin":
        vcpkg_command = "./vcpkg"
        vcpkg_packages_list.append("curl")
        # ScreenPlaySysInfo needs infoware on every platform. The d3d feature is
        # Windows-only, so mac/Linux take the plain port.
        vcpkg_packages_list.append("infoware")
        platform_command = commands_list()
        platform_command.add("chmod +x bootstrap-vcpkg.sh", vcpkg_path)
        platform_command.add("./bootstrap-vcpkg.sh", vcpkg_path, False)
        platform_command.add("chmod +x vcpkg", vcpkg_path)
        vcpkg_triplet = ["x64-osx", "arm64-osx"]
    elif system() == "Linux":
        vcpkg_command = "./vcpkg"
        vcpkg_packages_list.append("infoware")
        platform_command = commands_list()
        platform_command.add("chmod +x bootstrap-vcpkg.sh", vcpkg_path)
        platform_command.add("./bootstrap-vcpkg.sh", vcpkg_path, False)
        platform_command.add("chmod +x vcpkg", vcpkg_path)
        vcpkg_triplet = ["x64-linux"]
    else:
        raise NotImplementedError("Unknown system: {}".format(system()))

    # --- Build step list -------------------------------------------------------
    steps: list[tuple[str, callable]] = []

    def _step_godot():
        if not setup_godot.execute():
            raise RuntimeError("Unable to download godot")

    def _step_ffmpeg():
        if not download_ffmpeg.execute():
            raise RuntimeError("Unable to download ffmpeg")

    if not args.toolchain_only:
        steps.append(("Download Godot", _step_godot))
        steps.append(("Download FFmpeg", _step_ffmpeg))

    # We use our own vcpkg fork (kelteseth/screenplay-vcpkg) so we can ship the
    # patched godot-cpp port (GODOTCPP_TARGET fix, see godot-cpp#1882) and the
    # custom 64-osx-universal triplet until the fix lands upstream. remote set-url
    # keeps an existing microsoft-origin checkout working after the URL switch.
    vcpkg_repo = "https://gitlab.com/kelteseth/screenplay-vcpkg"
    steps.append(("Clone vcpkg", lambda: (
        execute(f"git clone {vcpkg_repo} vcpkg",
                project_source_parent_path, True),
        execute(f"git remote set-url origin {vcpkg_repo}", vcpkg_path, True),
        execute("git fetch origin", vcpkg_path),
        execute(f"git checkout {defines.VCPKG_VERSION}", vcpkg_path),
    )))

    steps.append(("Bootstrap vcpkg", lambda: platform_command.execute_commands()))

    steps.append(("vcpkg: remove outdated packages",
                  lambda: execute(f"{vcpkg_command} remove --outdated --recurse", vcpkg_path, False)))

    for triplet in vcpkg_triplet:
        vcpkg_packages = " ".join(vcpkg_packages_list)
        # capture triplet in default arg to avoid late-binding closure
        steps.append((
            f"vcpkg: install packages [{triplet}]",
            lambda t=triplet, p=vcpkg_packages: execute(
                f"{vcpkg_command} install {p} --triplet {t} --recurse "
                "--clean-buildtrees-after-build --clean-packages-after-build",
                vcpkg_path, False
            )
        ))

    if system() == "Darwin":
        steps.append(("macOS: make universal binaries",
                      lambda: macos_make_universal.execute()))

    if not args.skip_aqt:
        steps.append(("Download Qt via aqt",
                      lambda: setup_qt(verify_hashes=args.verify_qt,
                                       skip_debug_symbols=args.no_debug_symbols)))

    # --- Run all steps -------------------------------------------------------
    total_steps = len(steps)

    console.print(Panel(
        f"[bold]ScreenPlay Setup[/]  •  [dim]{system()}[/]  •  [dim]{total_steps} steps[/]",
        style="blue",
    ))

    for i, (label, fn) in enumerate(steps):
        run_step(i + 1, total_steps, label, fn)

    console.print(Panel("[bold green]\u2714  Setup complete![/]", style="green"))


if __name__ == "__main__":
    main()

