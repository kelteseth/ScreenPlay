#!/usr/bin/python3
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import os
import subprocess
from pathlib import Path
from typing import Optional
import util
from util import run, run_and_capture_output
from sys import stdout
import shlex

stdout.reconfigure(encoding='utf-8')


def listfiles(path):
    files = []
    ignored = ('.DS_Store',)  # Ignored files
    print(f"WALK: {path}")

    for dirName, _, fileList in os.walk(path):
        for fname in fileList:
            if fname in ignored:
                continue  # Skip ignored files

            file_path = os.path.join(dirName, fname)
            if os.path.isfile(file_path) and (fname.endswith('.a')):
                files.append(file_path)
                if os.path.islink(file_path):
                    print(f"Warning: file {file_path} is a symlink!")
                    print("Symlink target: ", os.readlink(file_path))
    return files

def is_mach_o_binary(file_path):
    """
    Check if a file is a Mach-O binary using the file command.
    """
    try:
        result = subprocess.run(["file", file_path], capture_output=True, text=True)
        return 'Mach-O' in result.stdout
    except Exception as e:
        print(f"Error checking file type of {file_path}: {e}")
        return False

# Merges x64 and arm64 vcpkg build into universal
def run_lipo():
    workspace_path = util.workspace_path()
    vcpkg_installed_path = str(Path(workspace_path).joinpath("vcpkg/installed/").absolute())
    arm64_dir = f"{vcpkg_installed_path}/arm64-osx" 
    x64_dir = f"{vcpkg_installed_path}/x64-osx" 
    universal_dir = f"{vcpkg_installed_path}/64-osx-universal" 
    # Ensure the universal directory is created and empty
    run(f"rm -rf {universal_dir}", workspace_path)
    # Copy the x64 build as a base for the universal build
    run(f"cp -a {arm64_dir} {universal_dir}", workspace_path)

    files = listfiles(str(universal_dir))

    for file in files:
        # Extract the relative path for file
        rel_path = os.path.relpath(file, universal_dir)

        # Construct the corresponding arm64 and x64 file paths
        arm64_file = os.path.join(arm64_dir, rel_path)
        x64_file = resolve_x64_counterpart(rel_path, x64_dir)
        
        if not x64_file:
            print(f"⚠️  Skipping {rel_path}: missing x86_64 counterpart")
            continue

        # Determine the universal filename (remove architecture suffixes)
        universal_rel_path = remove_arch_suffix(rel_path)
        universal_file = os.path.join(universal_dir, universal_rel_path)
        
        # If the filename changed, rename the file in universal_dir
        if universal_rel_path != rel_path:
            os.makedirs(os.path.dirname(universal_file), exist_ok=True)
            if os.path.exists(file) and file != universal_file:
                os.rename(file, universal_file)

        lipo_cmd = "lipo -create {} {} -output {}".format(
            shlex.quote(arm64_file), shlex.quote(x64_file), shlex.quote(universal_file))
        run(lipo_cmd)
        print(f"Processing binary file: {universal_file}")
        run(f"lipo -info {shlex.quote(universal_file)}")


def remove_arch_suffix(rel_path: str) -> str:
    """
    Remove architecture-specific suffixes from filenames to create universal binary names.
    E.g., libgodot-cpp.macos.template_debug.arm64.a -> libgodot-cpp.macos.template_debug.a
    """
    result = rel_path
    if ".arm64." in result:
        result = result.replace(".arm64.", ".")
    elif result.endswith("_arm64.a"):
        result = result.replace("_arm64.a", ".a")
    return result

def resolve_x64_counterpart(rel_path: str, x64_root: str) -> Optional[str]:
    candidates = [rel_path]

    if ".arm64." in rel_path:
        candidates.append(rel_path.replace(".arm64.", ".x86_64."))
    if rel_path.endswith("_arm64.a"):
        candidates.append(rel_path.replace("_arm64.a", "_x86_64.a"))

    for candidate in candidates:
        candidate_path = os.path.join(x64_root, candidate)
        if os.path.exists(candidate_path):
            return candidate_path

    return None

def fix_cmake_configs():
    """
    Fix CMake config files that reference architecture-specific library names.
    Updates paths to use universal binary names (without .arm64 or _arm64 suffixes).
    """
    workspace_path = Path(util.workspace_path())
    vcpkg_installed_path = workspace_path.joinpath("vcpkg/installed/64-osx-universal")
    
    # Find all CMake config files in share/ directory
    share_dir = vcpkg_installed_path.joinpath("share")
    if not share_dir.exists():
        print("No share directory found, skipping CMake config fixes")
        return
    
    cmake_files = list(share_dir.glob("**/*.cmake"))
    print(f"\nFixing CMake config files in {share_dir}")
    
    for cmake_file in cmake_files:
        try:
            content = cmake_file.read_text()
            original_content = content
            
            # Replace .arm64. with . in library paths
            content = content.replace(".arm64.a", ".a")
            content = content.replace("_arm64.a", ".a")
            content = content.replace(".x86_64.a", ".a")
            content = content.replace("_x86_64.a", ".a")
            
            if content != original_content:
                cmake_file.write_text(content)
                print(f"✅ Fixed: {cmake_file.relative_to(vcpkg_installed_path)}")
        except Exception as e:
            print(f"⚠️  Error processing {cmake_file}: {e}")

def check_fat_binary():
    # Ensure the script starts from the correct directory
    workspace_path = Path(util.workspace_path())

    dir = 'vcpkg/installed/64-osx-universal'
    universal_dir = str(workspace_path.joinpath(dir))
    print(f"check_fat_binary {universal_dir}")
    files = listfiles(universal_dir)
    
    for file in files:
        out = run_and_capture_output(f"lipo -info {file}")
        if out.startswith('Non-fat'):
            out = out.replace("\n","")
            print(f"❌ {out}")
        else:
            print(f"✅ {file}")

def execute():
    run_lipo()
    fix_cmake_configs()
    check_fat_binary()

if __name__ == "__main__":
    execute()
