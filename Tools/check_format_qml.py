#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import os
import subprocess
import argparse
import util
import defines
import hashlib
from format_util import find_files
from format_util import execute_threaded
from sys import stdout, exit
import shutil

stdout.reconfigure(encoding='utf-8')


def qmlformat_path():
    """Path to the qmlformat that ships with the Qt version this repo pins."""
    executable = "qmlformat.exe" if os.name == 'nt' else "qmlformat"
    return defines.QT_BIN_PATH.joinpath(executable)


def ensure_qmlformat():
    """Fail early and readably when qmlformat is missing.

    Without this the first worker raises FileNotFoundError from inside the
    process pool, which surfaces as a multiprocessing traceback that says
    nothing about what to install.
    """
    path = qmlformat_path()
    if not path.is_file():
        print(f"qmlformat not found at: {path}")
        print(f"That path is built from defines.QT_VERSION ({defines.QT_VERSION}) "
              f"and defines.QT_PLATFORM ({defines.QT_PLATFORM}).")
        print("Install that Qt with 'uv run Tools/setup.py', or point defines.QT_VERSION "
              "at the Qt version you have.")
        exit(1)
    return path


def run_qmlformat(file):
    """Formats `file` in place. Returns (ok, stderr)."""
    process = subprocess.run(
        [str(qmlformat_path()), "-i", file, "--semicolon-rule=essential"],
        capture_output=True)
    return process.returncode == 0, process.stderr.decode("utf-8", errors="replace")


def format_qml_file(file):
    ok, stderr = run_qmlformat(file)
    if not ok:
        print("Format FAILED: %s\n%s" % (file, stderr))
        return False
    print("Format: %s" % file)
    return True


def compute_md5(file_path):
    """Compute MD5 hash of the content of the given file."""
    with open(file_path, 'rb') as f:
        return hashlib.md5(f.read()).hexdigest()


# qmlformat has no --check mode, so the only way to know whether a file is
# already formatted is to format it and compare. We therefore work on a copy:
# the file is formatted in place, hashed against the untouched copy, and then
# always restored - --check must leave the working tree exactly as it found it.
def check_format_qml_file(file):
    backup_file = file + ".backup"
    # copy2 keeps the original mtime, which the restore below then puts back, so
    # a check run does not invalidate incremental build state.
    shutil.copy2(file, backup_file)
    try:
        ok, stderr = run_qmlformat(file)
        if not ok:
            print(f"{file} could not be parsed by qmlformat:\n{stderr}")
            return False

        if compute_md5(backup_file) != compute_md5(file):
            print(f"{file} is not correctly formatted.")
            return False
        return True
    finally:
        # Runs even if qmlformat crashed or was missing, so a failed run never
        # leaves .qml.backup litter behind or a half-formatted tree.
        shutil.move(backup_file, file)


def main(git_staged_only=False, check_only=False):
    ensure_qmlformat()

    exclude_folders = ("ThirdParty","Build", "ScreenPlayWallpaper/Godot/GDExtention/extern/godot-cpp")
    file_list = find_files(('.qml'), util.repo_root_path(),
                           git_staged_only, exclude_folders)

    if check_only:
        result = execute_threaded(file_list, check_format_qml_file)
        if not result:
            print("Some files are not correctly formatted!")
            exit(1)
    else:
        result = execute_threaded(file_list, format_qml_file)
        if not result:
            print("Some files could not be formatted!")
            exit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument('--s', '--stage-only', action="store_true", dest="stage_only", default=False,
                        help="Check/format only staged files")
    parser.add_argument('--c', '--check', action="store_true", dest="check_only", default=False,
                        help="Only check if files are correctly formatted without actually formatting them")

    args = parser.parse_args()
    main(args.stage_only, args.check_only)
