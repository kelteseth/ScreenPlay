#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Turn a ScreenPlay build log into a short, deduplicated diagnostics summary.

A full build log is thousands of lines; the errors that matter are a handful,
and the same header warning repeats once per translation unit. This script
extracts compiler (MSVC, clang, GCC), linker, moc, qmlcachegen/qmllint, CMake
and ninja diagnostics, deduplicates them, and prints errors first.

Usage:

    uv run Tools/build_output_parser.py -f Build/MSVC_Release/build.log

`Tools/build.py --log` produces that log and calls this automatically.

The summary is printed and also written to build_diagnostics.md next to the
log. Exit code: 1 when the log contains errors, 0 when it does not.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent

_ANSI_RE = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")

# MSVC cl.exe: file(line[,col]): [fatal] error|warning C1234: message
_MSVC_RE = re.compile(
    r"^(?P<file>.+?)\((?P<line>\d+)(?:,(?P<col>\d+))?\)\s*:\s+(?:fatal\s+)?"
    r"(?P<level>error|warning)\s+(?P<code>C\d{4,5})\s*:\s*(?P<msg>.+)$")

# MSVC link.exe: file.obj : [fatal] error LNK1234: message
_LINK_RE = re.compile(
    r"^(?P<file>.+?)\s*:\s+(?:fatal\s+)?(?P<level>error|warning)\s+"
    r"(?P<code>LNK\d{4,5})\s*:\s*(?P<msg>.+)$")

# clang / GCC / moc: file:line:col: error|warning: message [-Wflag]
_CLANG_RE = re.compile(
    r"^(?P<file>(?:[A-Za-z]:)?[^:]+?):(?P<line>\d+):(?:(?P<col>\d+):)?\s+"
    r"(?:fatal\s+)?(?P<level>error|warning)\s*:\s*(?P<msg>.+?)(?:\s+\[(?P<code>[^\]]+)\])?$")

# clang-cl on Windows: file(line,col): error|warning: message [-Wflag]
_CLANG_WIN_RE = re.compile(
    r"^(?P<file>.+?)\((?P<line>\d+),(?P<col>\d+)\)\s*:\s+(?:fatal\s+)?"
    r"(?P<level>error|warning)\s*:\s*(?P<msg>.+?)(?:\s+\[(?P<code>[^\]]+)\])?$")

# qmlcachegen / qmllint: Warning: file.qml:line:col: message [category]
_QML_RE = re.compile(
    r"^(?P<level>Warning|Error|Critical):\s+(?P<file>.+?\.(?:qml|js|mjs)):(?P<line>\d+):"
    r"(?:(?P<col>\d+):)?\s*(?P<msg>.+?)(?:\s+\[(?P<code>[a-z-]+)\])?$")

# CMake Error/Warning [(dev)] at file:line (command):
_CMAKE_RE = re.compile(
    r"^CMake (?P<level>Error|Warning)(?: \(dev\))?(?: at (?P<file>.+?):(?P<line>\d+))?[^:]*:\s*(?P<msg>.*)$")

# AutoMoc / AutoRcc / AutoUic problems
_AUTOGEN_RE = re.compile(r"^(?P<tool>Auto(?:Moc|Rcc|Uic)) (?P<level>error|warning)\b.*$", re.IGNORECASE)

# ninja: FAILED: <target>
_NINJA_FAILED_RE = re.compile(r"^FAILED:\s*(?P<target>.+)$")

# Paths we don't own; reported as a count unless --all is given.
_EXTERNAL_PARTS = ("/thirdparty/", "/vcpkg/", "/aqt/", "/vcpkg_installed/", "/program files", "/windows kits/")


@dataclass
class Diagnostic:
    level: str  # "error" | "warning"
    file: str
    line: int
    code: str
    msg: str
    tool: str
    count: int = 1

    def key(self) -> tuple:
        return (self.level, self.file.lower(), self.line, self.code, self.msg)


@dataclass
class Report:
    diagnostics: list[Diagnostic] = field(default_factory=list)
    failed_targets: list[str] = field(default_factory=list)
    external_hidden: int = 0


def read_log(path: Path) -> list[str]:
    """Read a log whatever encoding produced it.

    PowerShell 5.1's Tee-Object writes UTF-16LE, cmd pipes write the OEM code
    page, and everything else writes UTF-8.
    """
    raw = path.read_bytes()
    if raw.startswith((b"\xff\xfe", b"\xfe\xff")) or raw[1:200:2].count(0) > 50:
        text = raw.decode("utf-16", errors="replace")
    else:
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError:
            text = raw.decode("cp850", errors="replace")
    return text.splitlines()


def relative_path(path: str) -> str:
    cleaned = path.strip().strip('"').replace("\\", "/")
    try:
        return Path(cleaned).resolve().relative_to(REPO_ROOT).as_posix()
    except (ValueError, OSError):
        return cleaned


def is_external(path: str) -> bool:
    lowered = "/" + path.lower().lstrip("/")
    return any(part in lowered for part in _EXTERNAL_PARTS) or lowered.startswith(("/c:/program", "/usr/"))


def parse(lines: list[str]) -> Report:
    report = Report()
    found: dict[tuple, Diagnostic] = {}
    pending_cmake: Diagnostic | None = None

    def add(diag: Diagnostic) -> None:
        existing = found.get(diag.key())
        if existing:
            existing.count += 1
        else:
            found[diag.key()] = diag

    for raw in lines:
        line = _ANSI_RE.sub("", raw).rstrip()

        # CMake prints the message on the indented lines after the header.
        if pending_cmake is not None:
            if line.startswith("  ") and line.strip():
                pending_cmake.msg = (pending_cmake.msg + " " + line.strip()).strip()
                continue
            add(pending_cmake)
            pending_cmake = None

        stripped = line.strip()
        if not stripped:
            continue

        if m := _MSVC_RE.match(stripped):
            add(Diagnostic(m["level"], relative_path(m["file"]), int(m["line"]), m["code"], m["msg"].strip(), "msvc"))
        elif m := _LINK_RE.match(stripped):
            add(Diagnostic(m["level"], relative_path(m["file"]), 0, m["code"], m["msg"].strip(), "link"))
        elif m := _QML_RE.match(stripped):
            level = "warning" if m["level"] == "Warning" else "error"
            add(Diagnostic(level, relative_path(m["file"]), int(m["line"]), m["code"] or "", m["msg"].strip(), "qml"))
        elif m := _CLANG_WIN_RE.match(stripped):
            add(Diagnostic(m["level"], relative_path(m["file"]), int(m["line"]), m["code"] or "", m["msg"].strip(), "clang"))
        elif m := _CLANG_RE.match(stripped):
            add(Diagnostic(m["level"], relative_path(m["file"]), int(m["line"]), m["code"] or "", m["msg"].strip(), "clang"))
        elif m := _CMAKE_RE.match(stripped):
            pending_cmake = Diagnostic(m["level"].lower(), relative_path(m["file"] or "CMakeLists.txt"),
                                       int(m["line"] or 0), "", m["msg"].strip(), "cmake")
        elif m := _AUTOGEN_RE.match(stripped):
            add(Diagnostic(m["level"].lower(), "", 0, m["tool"], stripped, "autogen"))
        elif m := _NINJA_FAILED_RE.match(stripped):
            report.failed_targets.append(m["target"].strip())

    if pending_cmake is not None:
        add(pending_cmake)

    for diag in found.values():
        report.diagnostics.append(diag)
    return report


def split_external(report: Report, show_all: bool) -> Report:
    if show_all:
        return report
    kept = [d for d in report.diagnostics if not (d.file and is_external(d.file))]
    report.external_hidden = len(report.diagnostics) - len(kept)
    report.diagnostics = kept
    return report


def format_markdown(report: Report, log_path: Path | None) -> str:
    errors = [d for d in report.diagnostics if d.level == "error"]
    warnings = [d for d in report.diagnostics if d.level == "warning"]
    out = ["# Build diagnostics", ""]
    if log_path:
        out.append(f"Log: `{log_path}`")
    out.append(f"**{len(errors)} error(s), {len(warnings)} warning(s)** (deduplicated)")
    if report.external_hidden:
        out.append(f"{report.external_hidden} diagnostic(s) from third-party/Qt/SDK paths hidden (`--all` shows them).")
    out.append("")

    if report.failed_targets:
        out += ["## Failed ninja steps", ""]
        out += [f"- `{t}`" for t in report.failed_targets[:20]]
        out.append("")

    def section(title: str, diags: list[Diagnostic]) -> None:
        if not diags:
            return
        out.extend([f"## {title}", ""])
        for d in sorted(diags, key=lambda d: (d.file.lower(), d.line)):
            where = f"{d.file}:{d.line}" if d.line else (d.file or d.tool)
            code = f" `{d.code}`" if d.code else ""
            repeat = f" (x{d.count})" if d.count > 1 else ""
            out.append(f"- {where}{code} {d.msg}{repeat}")
        out.append("")

    section("Errors", errors)
    section("Warnings", warnings)
    if not errors and not warnings and not report.failed_targets:
        out.append("Clean.")
    return "\n".join(out).rstrip() + "\n"


def format_json(report: Report) -> str:
    return json.dumps({
        "failed_targets": report.failed_targets,
        "external_hidden": report.external_hidden,
        "diagnostics": [d.__dict__ for d in report.diagnostics],
    }, indent=2)


def summarize(log_path: Path, show_all: bool = False) -> tuple[str, bool]:
    """Parse a log, write build_diagnostics.md next to it, return (markdown, has_errors)."""
    report = split_external(parse(read_log(log_path)), show_all)
    markdown = format_markdown(report, log_path)
    (log_path.parent / "build_diagnostics.md").write_text(markdown, encoding="utf-8")
    has_errors = any(d.level == "error" for d in report.diagnostics) or bool(report.failed_targets)
    return markdown, has_errors


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Summarise ScreenPlay build output (compiler, linker, moc, QML, CMake).")
    parser.add_argument("-f", "--file", type=Path, required=True, help="Build log to parse")
    parser.add_argument("--json", action="store_true", help="Print JSON instead of markdown")
    parser.add_argument("--all", action="store_true", help="Include diagnostics from third-party and Qt paths")
    args = parser.parse_args()

    log_path = args.file.resolve()
    if not log_path.is_file():
        print(f"Log not found: {log_path}", file=sys.stderr)
        return 2
    if args.json:
        report = split_external(parse(read_log(log_path)), args.all)
        print(format_json(report))
        return 1 if any(d.level == "error" for d in report.diagnostics) or report.failed_targets else 0
    markdown, has_errors = summarize(log_path, args.all)
    print(markdown)
    return 1 if has_errors else 0


if __name__ == "__main__":
    sys.exit(main())
