#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import os
import sys
import shutil
import shlex
import util
from pathlib import Path

import defines
from rich_console import console
from download_util import stream_download


def download_godot(exe_zip_filename: str, export_templates: str,
                   download_destination_path: str,
                   progress=None, outer_task=None) -> bool:
    subfolder = f"{defines.GODOT_VERSION}-{defines.GODOT_RELEASE_TYPE}"
    base_url = f"{defines.GODOT_DOWNLOAD_SERVER}/{subfolder}"

    editor_url = f"{base_url}/{exe_zip_filename}"
    templates_url = f"{base_url}/{export_templates}"
    exe_dest = os.path.join(download_destination_path, exe_zip_filename)
    tpl_dest = os.path.join(download_destination_path, export_templates)

    stream_download(editor_url, exe_dest, exe_zip_filename, progress, outer_task)
    stream_download(templates_url, tpl_dest, export_templates, progress, outer_task)
    return True


def _godot_templates_base_dir() -> str:
    if sys.platform == "win32":
        return os.path.join(os.getenv('APPDATA'), "Godot/export_templates")
    if sys.platform == "linux":
        return os.path.join(str(Path.home()), ".local/share/godot/export_templates")
    if sys.platform == "darwin":
        return os.path.join(str(Path.home()), "Library/Application Support/Godot/export_templates")
    raise RuntimeError(f"Unsupported platform for Godot templates: {sys.platform}")


def unzip_godot(exe_zip_filepath: str, export_templates_filepath: str, destination_path: str) -> bool:
    console.print("[bold cyan]Extracting[/] Godot editor")
    if sys.platform == "darwin":
        # Use macOS's native `unzip` for the editor archive. Python's zipfile
        # doesn't preserve .app-bundle symlinks or unix file modes reliably,
        # which on CI has produced Godot.app folders that look present but are
        # missing Contents/MacOS/Godot. Remove any pre-existing bundle first
        # so we don't merge a stale cache layout into the fresh extraction.
        existing_app = Path(destination_path) / defines.GODOT_EDITOR_EXECUTABLE
        if existing_app.exists():
            console.print(f"  [dim]Removing previous Godot editor: {existing_app}[/]")
            shutil.rmtree(existing_app)
        util.run(f"unzip -oq {shlex.quote(exe_zip_filepath)} -d {shlex.quote(destination_path)}")
        editor_binary = existing_app / "Contents/MacOS/Godot"
        if not editor_binary.exists():
            console.print(f"[red]✗[/] Godot editor binary missing after extraction: {editor_binary}")
            return False
    else:
        util.unzip(exe_zip_filepath, destination_path)

    # The export templates contain a templates subfolder in which the content is. This is bad because it clashes
    # with the folder structure where the version comes after: /home/eli/.local/share/godot/export_templates/
    # Rename: AppData\Roaming\Godot\export_templates\templates
    # to    : AppData\Roaming\Godot\export_templates\3.4.stable
    godot_templates_dir = _godot_templates_base_dir()
    os.makedirs(godot_templates_dir, exist_ok=True)
    export_templates_destination_version = os.path.join(
        godot_templates_dir, f"{defines.GODOT_VERSION}.{defines.GODOT_RELEASE_TYPE}")

    if os.path.exists(export_templates_destination_version):
        console.print(f"  [dim]Removing previous export templates: {export_templates_destination_version}[/]")
        shutil.rmtree(export_templates_destination_version)

    console.print("[bold cyan]Extracting[/] Godot export templates")
    util.unzip(export_templates_filepath, godot_templates_dir)
    extracted_templates_path = os.path.join(godot_templates_dir, "templates")
    if not os.path.exists(extracted_templates_path):
        print(f"Error: expected templates folder missing at {extracted_templates_path}")
        return False
    os.rename(extracted_templates_path, export_templates_destination_version)

    for path in (exe_zip_filepath, export_templates_filepath):
        try:
            os.remove(path)
            console.print(f"  [dim]Removed {path}[/]")
        except OSError as error:
            console.print(f"[red]Error deleting file:[/] {error}")
            return False

    return True


def setup_godot(progress=None, outer_task=None) -> bool:
    console.print(f"Setting up Godot {defines.GODOT_VERSION} {defines.GODOT_RELEASE_TYPE}")
    destination_path = os.path.join(defines.THIRDPATH_PATH, "Godot")
    export_templates = f"Godot_v{defines.GODOT_VERSION}-{defines.GODOT_RELEASE_TYPE}_export_templates.tpz"
    export_templates_filepath = os.path.join(destination_path, export_templates)
    exe_zip_filepath = os.path.join(destination_path, defines.GODOT_EDITOR_DOWNLOAD_NAME)

    download_godot(defines.GODOT_EDITOR_DOWNLOAD_NAME, export_templates,
                   destination_path, progress, outer_task)
    if not unzip_godot(exe_zip_filepath, export_templates_filepath, destination_path):
        return False

    # Ensure the editor binary is executable where required
    if sys.platform == "linux":
        command = f"chmod +x {defines.GODOT_EDITOR_EXECUTABLE}"
        console.print(f"  [dim]Make executable: {command}[/]")
        util.run(command, destination_path)
    elif sys.platform == "darwin":
        editor_binary = Path(destination_path) / defines.GODOT_EDITOR_EXECUTABLE / "Contents/MacOS/Godot"
        if not editor_binary.exists():
            console.print(f"[red]✗[/] Godot editor binary missing after setup: {editor_binary}")
            return False
        command = f"chmod +x {shlex.quote(str(editor_binary))}"
        console.print(f"  [dim]Make executable: {command}[/]")
        util.run(command)

    return True


def execute(progress=None, outer_task=None) -> bool:
    repo_path = Path(util.repo_root_path())
    godot_path = repo_path / "ThirdParty" / "Godot"
    godot_path.mkdir(parents=True, exist_ok=True)

    # Check whether a *complete* Godot editor is already installed. On macOS we
    # have to look inside the .app bundle because a stale CI cache can leave an
    # empty Godot.app folder behind — the old name-only check would short-circuit
    # and skip the download, then the build would fail with "Godot editor not
    # found" downstream.
    if sys.platform == "darwin":
        editor_binary = godot_path / defines.GODOT_EDITOR_EXECUTABLE / "Contents/MacOS/Godot"
    else:
        editor_binary = godot_path / defines.GODOT_EDITOR_EXECUTABLE
    if editor_binary.exists():
        console.print(f"[green]✔[/] Godot [bold]{defines.GODOT_EDITOR_EXECUTABLE}[/] already exists.")
        return True

    return setup_godot(progress, outer_task)


if __name__ == "__main__":
    execute()

