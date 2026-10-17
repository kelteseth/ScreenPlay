#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Runs one widget from Content/ on its own, without the ScreenPlay app.

The widget gets its settings from --set instead of from ScreenPlay, and with
--tester-port a chuck client can drive it. Accounts (Twitch, Home Assistant)
are the real ones from Settings > Accounts unless --accounts-scope is given.

    uv run Tools/run_widget.py widget_home_assistant --set entities='["area.office"]' --tester-port 47123
    uv run Tools/run_widget.py widget_weather --set city=Oslo --log-rules "screenplay.integrations.*.debug=true"
"""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
EXE_NAME = "SPWidget.exe" if sys.platform == "win32" else "SPWidget"


def find_widget_exe(build_dir: Path | None) -> Path:
    if build_dir:
        exe = build_dir / "ScreenPlayWidget" / EXE_NAME
        if not exe.is_file():
            sys.exit(f"No {EXE_NAME} in {build_dir}. Build the SPWidget target first.")
        return exe
    candidates = sorted(REPO_ROOT.glob(f"Build/*/ScreenPlayWidget/{EXE_NAME}"), key=lambda p: p.stat().st_mtime, reverse=True)
    if not candidates:
        sys.exit(f"No {EXE_NAME} under Build/. Build the SPWidget target first.")
    return candidates[0]


def qt_bin_dir(exe: Path) -> Path | None:
    """The Qt bin dir the build was configured with, from its CMakeCache.txt."""
    cache = exe.parent.parent / "CMakeCache.txt"
    if not cache.is_file():
        return None
    match = re.search(r"^Qt6Core_DIR:PATH=(.+)$", cache.read_text(encoding="utf-8", errors="replace"), re.MULTILINE)
    if not match:
        return None
    qt_bin = Path(match.group(1)).resolve().parent.parent.parent / "bin"
    return qt_bin if qt_bin.is_dir() else None


def parse_settings(pairs: list[str]) -> dict:
    """key=value pairs; a value that is valid JSON (a list, a number, true) is
    taken as such, anything else as text."""
    settings = {}
    for pair in pairs:
        key, sep, value = pair.partition("=")
        if not sep:
            sys.exit(f"--set needs key=value, got: {pair}")
        try:
            settings[key] = json.loads(value)
        except json.JSONDecodeError:
            settings[key] = value
    return settings


def widget_command(exe: Path, folder: str, settings: dict, tester_port: int | None, theme: str) -> list[str]:
    project = REPO_ROOT / "Content" / folder
    if not (project / "project.json").is_file():
        sys.exit(f"No widget at {project}")
    command = [
        str(exe),
        "--standalone",
        "--projectpath", project.as_posix(),
        "--appID", f"standalone_{folder}",
        "--type", "QMLWidget",
        "--posX", "200",
        "--posY", "200",
        "--theme", theme,
    ]
    if settings:
        command += ["--settings", json.dumps(settings)]
    if tester_port:
        command += ["--tester-port", str(tester_port)]
    return command


def widget_env(exe: Path, accounts_scope: str | None, log_rules: str | None) -> dict:
    env = dict(os.environ)
    qt_bin = qt_bin_dir(exe)
    if qt_bin:
        env["PATH"] = str(qt_bin) + os.pathsep + env.get("PATH", "")
    if accounts_scope:
        env["SCREENPLAY_ACCOUNTS_SCOPE"] = accounts_scope
    if log_rules:
        env["QT_LOGGING_RULES"] = log_rules
    return env


def main() -> None:
    parser = argparse.ArgumentParser(description="Run one widget from Content/ without the ScreenPlay app.")
    parser.add_argument("folder", help="Widget folder in Content/, like widget_home_assistant")
    parser.add_argument("--set", dest="settings", action="append", default=[], metavar="KEY=VALUE", help="A widget setting, repeatable. JSON values are parsed: --set entities='[\"light.desk\"]'")
    parser.add_argument("--tester-port", type=int, help="Start the chuck tester server on this port")
    parser.add_argument("--theme", default="Dark", choices=["Dark", "Light", "System"])
    parser.add_argument("--accounts-scope", help="Use this account scope instead of the real accounts, like the UI tests do")
    parser.add_argument("--log-rules", help="QT_LOGGING_RULES for the widget, like \"screenplay.integrations.*.debug=true\"")
    parser.add_argument("--build-dir", type=Path, help="Build directory; defaults to the newest one with SPWidget")
    args = parser.parse_args()

    exe = find_widget_exe(args.build_dir)
    command = widget_command(exe, args.folder, parse_settings(args.settings), args.tester_port, args.theme)
    print(" ".join(command), flush=True)
    sys.exit(subprocess.call(command, env=widget_env(exe, args.accounts_scope, args.log_rules)))


if __name__ == "__main__":
    main()
