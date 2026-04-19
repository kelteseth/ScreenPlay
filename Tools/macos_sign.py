#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
from pathlib import Path
from build_config import BuildConfig
from util import run
from sys import stdout
stdout.reconfigure(encoding='utf-8')

IDENTITY = "Developer ID Application: Elias Steurer (V887LHYKRH)"
ENTITLEMENTS = "../../ScreenPlay/entitlements.plist"


def _codesign(target: str, cwd, entitlements: bool = True):
    """Sign a single target with hardened runtime and timestamp."""
    ent_flag = f'--entitlements "{ENTITLEMENTS}"' if entitlements else ""
    cmd = f'codesign -s "{IDENTITY}" --verbose --force --timestamp --options "runtime" {ent_flag} "{target}"'
    run(cmd, cwd=cwd)


def sign(build_config: BuildConfig):
    """Sign ScreenPlay.app inside-out (nested code first, then outer bundle).
    Apple recommends NOT using --deep: https://developer.apple.com/forums/thread/129980
    """
    app_dir = build_config.bin_dir
    contents_macos = Path(app_dir) / "ScreenPlay.app" / "Contents" / "MacOS"

    print("=== Step 1: Sign standalone dylibs in Contents/MacOS/ ===")
    for dylib in sorted(contents_macos.glob("*.dylib")):
        print(f"  Signing {dylib.name}")
        _codesign(f"ScreenPlay.app/Contents/MacOS/{dylib.name}", cwd=app_dir, entitlements=False)

    print("=== Step 2: Sign Frameworks ===")
    frameworks_dir = Path(app_dir) / "ScreenPlay.app" / "Contents" / "Frameworks"
    if frameworks_dir.exists():
        for item in sorted(frameworks_dir.iterdir()):
            print(f"  Signing {item.name}")
            _codesign(f"ScreenPlay.app/Contents/Frameworks/{item.name}", cwd=app_dir, entitlements=False)

    print("=== Step 3: Sign nested ScreenPlayWallpaperGodot.app ===")
    godot_wallpaper_app = contents_macos / "ScreenPlayWallpaperGodot.app"
    if godot_wallpaper_app.exists():
        # Sign the embedded GDExtension dylib first
        gd_frameworks = godot_wallpaper_app / "Contents" / "Frameworks"
        if gd_frameworks.exists():
            for dylib in sorted(gd_frameworks.glob("*.dylib")):
                print(f"  Signing ScreenPlayWallpaperGodot.app/Contents/Frameworks/{dylib.name}")
                _codesign(
                    f"ScreenPlay.app/Contents/MacOS/ScreenPlayWallpaperGodot.app/Contents/Frameworks/{dylib.name}",
                    cwd=app_dir, entitlements=False)
        # Sign the bundle itself (needs disable-library-validation for GDExtension loading)
        print(f"  Signing ScreenPlayWallpaperGodot.app bundle")
        _codesign("ScreenPlay.app/Contents/MacOS/ScreenPlayWallpaperGodot.app", cwd=app_dir, entitlements=True)

    print("=== Step 4: Sign nested Godot.app (editor) ===")
    godot_editor_app = contents_macos / "Godot.app"
    if godot_editor_app.exists():
        print(f"  Signing Godot.app bundle")
        _codesign("ScreenPlay.app/Contents/MacOS/Godot.app", cwd=app_dir, entitlements=True)

    print("=== Step 5: Sign additional executables in Contents/MacOS/ ===")
    # Sign non-main executables and scripts (ScreenPlayWallpaper, ScreenPlayWidget, .command scripts, etc.)
    main_executable = "ScreenPlay"
    skip_extensions = {".dylib", ".app"}
    for exe in sorted(contents_macos.iterdir()):
        if exe.is_dir():
            continue
        if exe.suffix in skip_extensions:
            continue
        if exe.name == main_executable or exe.name.startswith("."):
            continue
        if exe.stat().st_size > 0:
            print(f"  Signing {exe.name}")
            _codesign(f"ScreenPlay.app/Contents/MacOS/{exe.name}", cwd=app_dir, entitlements=True)

    print("=== Step 6: Sign top-level ScreenPlay.app ===")
    _codesign("ScreenPlay.app", cwd=app_dir, entitlements=True)

    print("=== Verify signature ===")
    run("codesign --verify --verbose=4 'ScreenPlay.app/'",
        cwd=app_dir)

    # Note the profile is the one name of the first step of (App Store Connect API) in the macOSSigning.md
    # xcrun notarytool submit "ScreenPlay.app.zip" --keychain-profile "ScreenPlay" --wait
    # xcrun stapler staple "ScreenPlay.app"
    print("Packing .apps for upload")
    run("ditto -c -k --keepParent 'ScreenPlay.app' 'ScreenPlay.app.zip'",
        cwd=build_config.bin_dir)

    # run this  if you get an error:
    # `xcrun notarytool log --apple-id "xxxxx@xxxx.com"  --password "xxxx-xxxx-xxxx-xxxx" --team-id "xxxxxxxxxxx"  <ID>`
    # Processing complete
    # id: xxxxxx-xxxxxx-xxxx-xxxxx-xxxxx
    # status: Invalid
    print("Run xcnotary submit")
    run("xcrun notarytool submit --keychain-profile 'ScreenPlay' ScreenPlay.app.zip  --wait",
        cwd=build_config.bin_dir)

    print("Run stapler staple")
    run("xcrun stapler staple ScreenPlay.app", cwd=build_config.bin_dir)
    print("Run spctl assess")
    run("spctl --assess --verbose  'ScreenPlay.app/'", cwd=build_config.bin_dir)

    print("Remove ScreenPlay.app.zip.")
    run("rm ScreenPlay.app.zip",  cwd=build_config.bin_dir)


def sign_dmg(build_config: BuildConfig):
    # Sign the DMG
    run("codesign -f -s \"3rd Party Mac Developer Installer: Elias Steurer (V887LHYKRH)\" --timestamp  -f --deep \"ScreenPlay-Installer.dmg\"", cwd=build_config.build_folder)

    # Verify the DMG's signature
    run("codesign --verify --verbose=4  \"ScreenPlay-Installer.dmg\"",
        cwd=build_config.build_folder)

    # Pack the DMG for notarization
    run("ditto -c -k --keepParent ScreenPlay-Installer.dmg ScreenPlay-Installer.dmg.zip",
        cwd=build_config.build_folder)

    # Notarize the DMG using notarytool
    run("xcrun notarytool submit ScreenPlay-Installer.dmg.zip --keychain-profile 'ScreenPlay' --wait",
        cwd=build_config.build_folder)

    # Staple the notarization ticket to the DMG
    run("xcrun stapler staple ScreenPlay-Installer.dmg",
        cwd=build_config.build_folder)

    # Check the notarization status for the DMG
    run("spctl --assess --verbose  \"ScreenPlay-Installer.dmg\"",
        cwd=build_config.build_folder)

    # Clean up the zip file
    run("rm ScreenPlay-Installer.dmg.zip", cwd=build_config.build_folder)
