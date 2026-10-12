#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Runs inside a CI image build (Dockerfile.*): runs the repo's own Tools/setup.py
# (vcpkg packages, Qt, Godot, FFmpeg) and setup_linux.sh (ECM, layer-shell-qt)
# and keeps the results in /opt/screenplay, so the versions come from
# Tools/defines.py and the scripts. The Dockerfile copies only the files these
# need, so a change to any of them rebuilds this layer and nothing else does.
# CI jobs link the results into their checkout with link_baked_deps.sh; their
# own setup.py run then finds everything current and only tops it up when a
# branch changed defines.py before the image was rebuilt.
set -euo pipefail

curl -LsSf https://astral.sh/uv/install.sh | sh
export PATH="$HOME/.local/bin:$PATH"

cd /opt/screenplay/src
uv sync
uv run python Tools/setup.py --no-debug-symbols
# Builds against the Qt that setup.py just installed into /opt/screenplay/aqt.
bash Tools/setup_linux.sh
touch /opt/screenplay/.source-deps-installed

mv ThirdParty/Godot /opt/screenplay/godot
mv ThirdParty/ffmpeg /opt/screenplay/ffmpeg
# The build compiles layer-shell-qt from this source tree (ThirdParty/CMakeLists.txt),
# so the job needs it in its checkout, not only the installed copy.
mv ThirdParty/layer-shell-qt /opt/screenplay/layer-shell-qt
# The export templates cover every platform (over 1 GB); CI only exports for Linux.
find "$HOME/.local/share/godot/export_templates" -type f ! -name 'linux_*' ! -name version.txt -delete

cd /
# vcpkg keeps the tools it fetched (cmake, ninja) in downloads/tools; drop only the archives.
find /opt/screenplay/vcpkg/downloads -maxdepth 1 -type f -delete
rm -rf /opt/screenplay/src /opt/screenplay/vcpkg/buildtrees "$HOME/.cache"
