#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""PreToolUse hook: block C++/QML edits until the matching style skill is loaded.

The model only loads skills when it thinks the task needs them, and it often
skips them when a session starts as debugging or build work and drifts into
code. Exit code 2 blocks the tool call and shows stderr to the model.
"""
import json
import re
import sys
from pathlib import Path

RULES = [
    ((".h", ".hpp", ".cpp"), "cpp-style", r"cpp-style"),
    ((".qml",), "qt-qml", r"(?:qt-development-skills:)?qt-qml"),
]


def skill_loaded(transcript: str, pattern: str) -> bool:
    # Covers both the Skill tool and the user typing /<skill>.
    return re.search(
        rf'"skill"\s*:\s*"{pattern}"|<command-name>/?{pattern}</command-name>',
        transcript,
    ) is not None


def main() -> int:
    try:
        data = json.load(sys.stdin)
        file_path = data["tool_input"]["file_path"].lower()
        transcript = Path(data["transcript_path"]).read_text(encoding="utf-8", errors="replace")
    except (KeyError, TypeError, ValueError, OSError):
        return 0

    for suffixes, skill, pattern in RULES:
        if file_path.endswith(suffixes) and not skill_loaded(transcript, pattern):
            print(
                f"Load the `{skill}` skill with the Skill tool before editing "
                f"{Path(file_path).name}, then retry this edit.",
                file=sys.stderr,
            )
            return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
