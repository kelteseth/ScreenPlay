#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Run by the Linux CI jobs (.gitlab/ci/base_jobs.yml) before setup.py: points the
# paths setup.py and the build use at the copies bake_toolchain.sh put in the
# image. Replaces whatever a previous job left in the shared builds volume, and
# skips anything an older image lacks, so setup.py fetches that as before.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

for pair in vcpkg:../vcpkg aqt:../aqt godot:ThirdParty/Godot ffmpeg:ThirdParty/ffmpeg \
    layer-shell-qt:ThirdParty/layer-shell-qt; do
    src="/opt/screenplay/${pair%%:*}"
    dst="${pair#*:}"
    [ -d "$src" ] || continue
    [ -L "$dst" ] || rm -rf "$dst"
    ln -sfn "$src" "$dst"
    echo "Linked $dst -> $src"
done
