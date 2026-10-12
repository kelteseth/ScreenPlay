#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Runs inside a CI image build (Dockerfile.*): builds the vcpkg packages and
# installs Qt into /opt/screenplay with the repo's own Tools/setup.py, so the
# versions come from Tools/defines.py. The Dockerfile copies only the files
# setup.py needs, so a change to any of them rebuilds this layer and nothing
# else does. CI jobs symlink ../vcpkg and ../aqt to these (.gitlab/ci/base_jobs.yml);
# their own setup.py run then finds everything current and only tops it up when
# a branch changed defines.py before the image was rebuilt.
set -euo pipefail

curl -LsSf https://astral.sh/uv/install.sh | sh
export PATH="$HOME/.local/bin:$PATH"

cd /opt/screenplay/src
uv sync
uv run python Tools/setup.py --toolchain-only --no-debug-symbols

cd /
rm -rf /opt/screenplay/src /opt/screenplay/vcpkg/downloads \
    /opt/screenplay/vcpkg/buildtrees "$HOME/.cache"
