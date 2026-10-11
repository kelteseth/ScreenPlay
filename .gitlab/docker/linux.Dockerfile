# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#
# Linux CI build image. It is built on the docker_internal_vm runner host and
# never pushed; the runner's pull_policy "if-not-present" lets jobs use it.
# Rebuild after changing the package list:
#   docker build -t screenplay-ci/linux:26.04 -f .gitlab/docker/linux.Dockerfile .gitlab/docker
FROM ubuntu:26.04

# Ubuntu 26.04 ships gcc 15, cmake 4.x and libwayland 1.24 out of the box, so
# no gcc PPA, no kitware repo and no libwayland source build are needed here.
# libwayland >= 1.23 is required: Qt 6.11's QtWaylandClient headers reference
# the wl_fixes interface, which only exists in core Wayland from 1.23 onwards.
# libvulkan-dev provides <vulkan/vulkan.h>; without it Qt's QVulkanInstance
# is an incomplete type and ScreenPlayCore's graphics API probe fails to build.
# libpipewire-0.3-dev provides the loopback capture backend for the audio
# visualizer widgets (ScreenPlaySysInfo); without it it builds a silent stub.
RUN export DEBIAN_FRONTEND=noninteractive \
    && apt-get update -y \
    && apt-get install -y python3-venv libwayland-dev wayland-protocols libvulkan-dev libpipewire-0.3-dev curl wget zip unzip tar git pkg-config 'libxcb-*' libfontconfig-dev apt-transport-https ca-certificates gnupg software-properties-common python3 python3-pip build-essential cmake libgl1-mesa-dev mesa-common-dev lld ninja-build 'libxkbcommon-*' libx11-dev xserver-xorg-dev xorg-dev \
    && apt-get clean \
    && rm -rf /var/lib/apt/lists/*

COPY --from=ghcr.io/astral-sh/uv:latest /uv /uvx /usr/local/bin/
