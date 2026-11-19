#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
"""Move translations between the Qt .ts files and plain JSON.

    export <lang> <out.json>     every string of a language, grouped by context
    import <lang> <json>...      write translations back and mark them finished
    check  [<lang>...]           placeholders, tags, plural forms, missing strings

<lang> is the part after "ScreenPlay_" in the file name, for example de or pt_BR.
See .claude/skills/translation/SKILL.md for the workflow.
"""
import argparse
import hashlib
import json
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

import util

sys.stdout.reconfigure(encoding='utf-8')

TS_DIR = Path(util.repo_root_path()) / "ScreenPlay" / "translations"
PLACEHOLDER = re.compile(r"%(?:L?\d+|n)")
TAG = re.compile(r"</?[a-zA-Z][^>]*>")
URL = re.compile(r"(?:https?|steam)://[^\s'\"<]+")


def ts_path(lang: str) -> Path:
    path = TS_DIR / f"ScreenPlay_{lang}.ts"
    if not path.exists():
        sys.exit(f"No such translation file: {path}")
    return path


def message_id(context: str, message: ET.Element) -> str:
    key = "\x1f".join([context, message.findtext("source") or "", message.findtext("comment") or ""])
    return hashlib.sha1(key.encode("utf-8")).hexdigest()[:10]


def messages(tree: ET.ElementTree):
    for context in tree.getroot().findall("context"):
        name = context.findtext("name")
        for message in context.findall("message"):
            yield name, message_id(name, message), message


def current_translation(message: ET.Element):
    translation = message.find("translation")
    if message.get("numerus") == "yes":
        return [form.text or "" for form in translation.findall("numerusform")]
    return translation.text or ""


def write_ts(tree: ET.ElementTree, path: Path) -> None:
    ET.indent(tree, space="    ")
    body = ET.tostring(tree.getroot(), encoding="unicode")
    path.write_text(f'<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n{body}\n',
                    encoding="utf-8", newline="\n")


def cmd_export(args) -> int:
    tree = ET.parse(ts_path(args.lang))
    contexts: dict[str, list] = {}
    for context, mid, message in messages(tree):
        translation = message.find("translation")
        entry = {"id": mid, "source": message.findtext("source") or ""}
        for tag in ("comment", "extracomment"):
            if message.findtext(tag):
                entry[tag] = message.findtext(tag)
        if message.get("numerus") == "yes":
            entry["plural_forms"] = max(1, len(translation.findall("numerusform")))
        current = current_translation(message)
        if any(current) if isinstance(current, list) else current:
            entry["current"] = current
        contexts.setdefault(context, []).append(entry)
    out = {"language": args.lang, "contexts": contexts}
    Path(args.out).write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")
    print(f"Exported {sum(len(v) for v in contexts.values())} strings to {args.out}")
    return 0


def cmd_import(args) -> int:
    new: dict[str, object] = {}
    for file in args.json:
        new.update(json.loads(Path(file).read_text(encoding="utf-8")))

    path = ts_path(args.lang)
    tree = ET.parse(path)
    applied = 0
    seen = set()
    for _, mid, message in messages(tree):
        seen.add(mid)
        if mid not in new:
            continue
        value = new[mid]
        translation = message.find("translation")
        if message.get("numerus") == "yes":
            forms = translation.findall("numerusform")
            if not isinstance(value, list) or len(value) != max(1, len(forms)):
                sys.exit(f"{mid}: needs a list of {max(1, len(forms))} plural forms")
            for form in forms:
                translation.remove(form)
            for text in value:
                ET.SubElement(translation, "numerusform").text = text
        else:
            if not isinstance(value, str):
                sys.exit(f"{mid}: needs a string")
            translation.text = value
        translation.attrib.pop("type", None)
        applied += 1

    unknown = sorted(set(new) - seen)
    write_ts(tree, path)
    print(f"{args.lang}: applied {applied} translations")
    if unknown:
        print(f"{args.lang}: {len(unknown)} unknown ids ignored: {', '.join(unknown[:10])}")
    return 0


def check_text(source: str, text: str) -> list[str]:
    problems = []
    if sorted(PLACEHOLDER.findall(source)) != sorted(PLACEHOLDER.findall(text)):
        problems.append("placeholders differ")
    if sorted(TAG.findall(source)) != sorted(TAG.findall(text)):
        problems.append("HTML tags differ")
    if sorted(URL.findall(source)) != sorted(URL.findall(text)):
        problems.append("URLs differ")
    if source.count("\n") != text.count("\n"):
        problems.append("line breaks differ")
    if (source[:1] == " ") != (text[:1] == " ") or (source[-1:] == " ") != (text[-1:] == " "):
        problems.append("leading/trailing space differs")
    return problems


def cmd_check(args) -> int:
    langs = args.langs or sorted(p.stem.removeprefix("ScreenPlay_") for p in TS_DIR.glob("ScreenPlay_*.ts"))
    failed = False
    for lang in langs:
        tree = ET.parse(ts_path(lang))
        unfinished = 0
        problems = []
        for context, mid, message in messages(tree):
            source = message.findtext("source") or ""
            translation = message.find("translation")
            if translation.get("type") == "unfinished":
                unfinished += 1
                continue
            current = current_translation(message)
            for text in current if isinstance(current, list) else [current]:
                if not text.strip() and source.strip():
                    problems.append(f"  {mid} {context}: empty translation for {source!r}")
                    continue
                # A plural form may leave %n out when the form only ever stands for one count.
                expected = source if not isinstance(current, list) or "%n" in text else source.replace("%n", "")
                for problem in check_text(expected, text if expected is source else text.replace("%n", "")):
                    problems.append(f"  {mid} {context}: {problem}: {source!r} -> {text!r}")
        print(f"{lang}: {unfinished} unfinished, {len(problems)} problems")
        print("\n".join(problems), end="\n" if problems else "")
        failed = failed or unfinished > 0 or bool(problems)
    return 1 if failed else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    export = sub.add_parser("export")
    export.add_argument("lang")
    export.add_argument("out")
    export.set_defaults(func=cmd_export)
    imp = sub.add_parser("import")
    imp.add_argument("lang")
    imp.add_argument("json", nargs="+")
    imp.set_defaults(func=cmd_import)
    check = sub.add_parser("check")
    check.add_argument("langs", nargs="*")
    check.set_defaults(func=cmd_check)
    args = parser.parse_args()
    return args.func(args)


if __name__ == '__main__':
    sys.exit(main())
