#!/usr/bin/env bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Build (and optionally push) the ScreenPlay CI base images locally, so you can
# reproduce the CI environment on your machine and iterate fast:
#
#   ./Tools/docker/build_images.sh              # build both images locally
#   ./Tools/docker/build_images.sh fedora44     # build just one
#   PUSH=1 ./Tools/docker/build_images.sh        # build and push to the registry
#
# Pushing needs a `docker/podman login registry.gitlab.com` first. Normally you
# do NOT need to push by hand: CI rebuilds and pushes the images automatically
# whenever the Dockerfile or setup_linux.sh changes (see .gitlab/ci/image_jobs.yml).
# A local push is only for a quick out-of-band refresh; this script is mostly for
# building the image locally to reproduce/debug the CI environment.
#
# Run the resulting environment locally, e.g. to debug an AppImage/linuxdeploy
# step, with the repo mounted:
#
#   docker run --rm -it -v "$PWD":/src -w /src \
#       registry.gitlab.com/kelteseth/screenplay/ci-fedora44:latest bash
set -euo pipefail

# Repo root = two levels up from this script (Tools/docker/ -> repo root).
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

# Registry namespace. Override with REGISTRY=... to push somewhere else.
REGISTRY="${REGISTRY:-registry.gitlab.com/kelteseth/screenplay}"
TAG="${TAG:-latest}"
PUSH="${PUSH:-0}"

# Prefer docker, fall back to podman.
ENGINE="${ENGINE:-}"
if [[ -z "${ENGINE}" ]]; then
    if command -v docker >/dev/null 2>&1; then
        ENGINE=docker
    elif command -v podman >/dev/null 2>&1; then
        ENGINE=podman
    else
        echo "error: neither docker nor podman found on PATH" >&2
        exit 1
    fi
fi

# Distro key -> Dockerfile + image name.
build_one() {
    local key="$1"
    local dockerfile="${SCRIPT_DIR}/Dockerfile.${key}"
    local image="${REGISTRY}/ci-${key}:${TAG}"

    if [[ ! -f "${dockerfile}" ]]; then
        echo "error: no Dockerfile for '${key}' at ${dockerfile}" >&2
        exit 1
    fi

    echo "==> Building ${image}"
    "${ENGINE}" build -f "${dockerfile}" -t "${image}" "${REPO_ROOT}"

    if [[ "${PUSH}" == "1" ]]; then
        echo "==> Pushing ${image}"
        "${ENGINE}" push "${image}"
    fi
}

targets=("$@")
if [[ ${#targets[@]} -eq 0 ]]; then
    targets=(fedora44 ubuntu2604)
fi

for t in "${targets[@]}"; do
    build_one "${t}"
done

echo "==> Done (engine: ${ENGINE}, push: ${PUSH})"
