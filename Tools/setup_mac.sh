#!/bin/bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Installs the macOS build tools via Homebrew. Run once before `uv run Tools/setup.py`.
# Safe to re-run: brew skips what is already installed.
set -euo pipefail

if ! xcode-select -p &> /dev/null; then
    echo "Xcode Command Line Tools are missing. Starting their installer;"
    echo "re-run this script once it has finished."
    xcode-select --install
    exit 1
fi

if ! command -v brew &> /dev/null; then
    echo "Error: Homebrew is not installed. Get it from https://brew.sh and re-run."
    exit 1
fi

# clang-format: the formula, not llvm, because llvm is keg-only and stays off PATH.
brew install cmake ninja ccache git uv clang-format pkg-config

echo "Done. Next: uv run Tools/setup.py"
