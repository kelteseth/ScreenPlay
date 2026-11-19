#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import os
import util
import sys
from pathlib import Path
import defines
from execute_util import execute

sys.stdout.reconfigure(encoding='utf-8')

# Modules that are loaded into the process of the module owning the .ts files,
# so their strings must end up in the same .qm.
EXTRA_SOURCES = {
    "ScreenPlay": ["ScreenPlayCore", "ScreenPlayWorkshop"],
}


def search_translations(root_dir):
    translations_files = []
    for dirpath, dirnames, filenames in os.walk(root_dir):
        # Vendored code keeps its own translations.
        dirnames[:] = [d for d in dirnames if d not in ("ThirdParty", "Build")]
        if "translations" in dirnames:
            translations_dir = os.path.join(dirpath, "translations")
            for file in os.listdir(translations_dir):
                if file.endswith(".ts"):
                    translations_files.append(
                        os.path.join(translations_dir, file))
    return translations_files


def main():

    translations = search_translations(os.path.join(util.repo_root_path(), ""))

    if translations:
        print("Found translations:")
        for translation in translations:
            print(translation)
    else:
        print("No translations found.")

    executable = "lupdate"
    if os.name == 'nt':
        executable = "lupdate.exe"
    qt_bin_path = defines.QT_BIN_PATH
    executable = os.path.join(qt_bin_path, executable)

    for translation in translations:
        ts = Path(translation)
        source_path = ts.parent.parent.resolve()
        sources = [source_path] + [
            source_path.parent / extra for extra in EXTRA_SOURCES.get(source_path.name, [])]
        source_args = " ".join(f'"{source}"' for source in sources)
        print(f"LUpdate: {translation}. Using sources: {source_args}")
        # English is the source language. Its file only gives the %n strings real plural forms.
        plural_only = "-pluralonly " if ts.stem.endswith("_en") else ""
        execute(command=f'"{executable}" {plural_only}-noobsolete -locations none -recursive {source_args} -ts "{translation}"',
                workingDir=ts.parent.resolve(),)


if __name__ == '__main__':
    main()
