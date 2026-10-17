#!/bin/bash
# SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

# Exit on any error
set -e

# Usage:
#   ./Tools/setup_linux.sh                 # build source deps (ECM, layer-shell-qt)
#   ./Tools/setup_linux.sh --system-deps   # only install distro packages, then exit
#   ./Tools/setup_linux.sh --all           # install distro packages + build source deps
#
# The CI base images (Tools/docker/Dockerfile.*) bake the distro packages by
# running `--system-deps` at image build time, so the per-job CI before_script
# only needs the default (source deps) here. A bare-metal Linux developer wants
# `--all` for a first-time setup.

# Function to get the project root directory
get_project_root() {
    local current_dir="$PWD"
    while [[ ! -d "$current_dir/Tools" && "$current_dir" != "/" ]]; do
        current_dir="$(dirname "$current_dir")"
    done
    
    if [[ ! -d "$current_dir/Tools" ]]; then
        echo "Error: Could not find project root directory containing Tools folder"
        exit 1
    fi
    
    echo "$current_dir"
}

# Determine if we need sudo (only for non-root, non-CI environments)
if [[ -z "$CI" && "$(id -u)" != "0" ]]; then
    if ! command -v sudo &> /dev/null; then
        echo "Error: sudo is not available. Please install sudo first."
        exit 1
    fi
    SUDO="sudo"
else
    SUDO=""
fi

# Install the distro system packages ScreenPlay needs to build and to package
# the AppImage. This is the single source of truth for that list: the CI base
# images call it at build time (Tools/docker/Dockerfile.*) and bare-metal devs
# get it via `--all`. Rationale per package group:
#
# - Wayland/Vulkan/GL/X11 dev libs: what Qt 6.11 and layer-shell-qt link against.
#   libwayland >= 1.23 is required for Qt 6.11's QtWaylandClient (wl_fixes);
#   Ubuntu 26.04 / Fedora 44 / Arch all ship a new enough libwayland. libvulkan
#   provides <vulkan/vulkan.h> for Qt's QVulkanInstance / the graphics API probe.
# - PipeWire dev headers: the loopback capture backend for the audio visualizer
#   widgets (ScreenPlaySysInfo); without them it builds a silent stub.
# - patchelf, file, desktop-file-utils: used by Tools/build_appimage.py and
#   linuxdeploy when packaging the AppImage.
# - nss + nspr: NSS/NSPR runtime SPWidget pulls in through QtWebEngine; without
#   them linuxdeploy aborts with "Could not find dependency: libnspr4.so".
# - ALSA (libasound.so.2): QtWebEngine's audio backend; without it linuxdeploy
#   aborts with "Could not find dependency: libasound.so.2".
# - PulseAudio (libpulse.so.0): our bundled ffmpeg's libavformat.so.61 links it;
#   without it linuxdeploy aborts with "Could not find dependency: libpulse.so.0".
# - libxkbfile (libxkbfile.so.1): Qt's X11 keyboard handling in SPWidget; without
#   it linuxdeploy aborts with "Could not find dependency: libxkbfile.so.1".
#   Ubuntu gets it transitively via xorg-dev; Fedora needs libxkbfile-devel.
# - Fedora only: python3-devel gives Python.h (CPython 3.14 has no prebuilt
#   brotli wheel, so `uv sync` compiles it from source); perl-core restores the
#   core Perl modules (IPC::Cmd, ...) vcpkg's openssl Configure needs;
#   libstdc++-static provides libstdc++.a for godot-cpp's -static-libstdc++
#   GDExtension link (Ubuntu ships it via build-essential's libstdc++-*-dev).
install_system_packages() {
    if command -v apt-get &> /dev/null; then
        echo "Installing system packages via apt..."
        export DEBIAN_FRONTEND=noninteractive
        $SUDO apt-get update -y
        $SUDO apt-get install -y \
            python3-venv libwayland-dev wayland-protocols libvulkan-dev curl wget \
            zip unzip tar git pkg-config 'libxcb-*' libfontconfig-dev \
            apt-transport-https ca-certificates gnupg software-properties-common \
            python3 python3-pip build-essential cmake libgl1-mesa-dev \
            mesa-common-dev lld ninja-build 'libxkbcommon-*' libx11-dev \
            xserver-xorg-dev xorg-dev patchelf file desktop-file-utils libnss3 \
            libnspr4 libasound2-dev libpulse-dev libpipewire-0.3-dev libsecret-1-dev
    elif command -v dnf &> /dev/null; then
        echo "Installing system packages via dnf..."
        $SUDO dnf install -y \
            gcc gcc-c++ libstdc++-static make cmake ninja-build lld git curl wget \
            zip unzip tar file patchelf desktop-file-utils pkgconf-pkg-config \
            python3 python3-pip python3-devel perl-core \
            wayland-devel wayland-protocols-devel vulkan-loader-devel \
            mesa-libGL-devel mesa-libEGL-devel 'libxkbcommon*' 'libxcb*' \
            'xcb-util*' libX11-devel libxkbfile-devel libXrender-devel \
            libXi-devel libXext-devel libXfixes-devel libXcursor-devel \
            libXrandr-devel libXcomposite-devel libXtst-devel libXdamage-devel \
            fontconfig-devel freetype-devel nss nspr alsa-lib pulseaudio-libs \
            pipewire-devel libsecret-devel
        $SUDO dnf clean all
    elif command -v pacman &> /dev/null; then
        echo "Installing system packages via pacman..."
        $SUDO pacman -Syu --noconfirm --needed \
            base-devel cmake ninja lld git curl wget zip unzip tar file patchelf \
            desktop-file-utils pkgconf python python-pip perl \
            wayland wayland-protocols vulkan-headers vulkan-icd-loader mesa \
            libxkbcommon libxkbcommon-x11 libxcb xcb-util xcb-util-cursor \
            xcb-util-image xcb-util-keysyms xcb-util-renderutil xcb-util-wm \
            libx11 libxkbfile libxrender libxi libxext libxfixes libxcursor \
            libxrandr libxcomposite libxtst libxdamage fontconfig freetype2 \
            nss nspr alsa-lib libpulse pipewire libsecret
        $SUDO pacman -Scc --noconfirm
    else
        echo "Error: unsupported distro (none of apt-get, dnf or pacman found)."
        echo "Install the equivalent Wayland/Vulkan/GL/X11 dev libraries, plus"
        echo "patchelf/file/desktop-file-utils and nss/nspr/alsa/pulseaudio, manually."
        exit 1
    fi
    echo "System packages installed."
}

# Function to handle cmake configuration with error checking
configure_cmake() {
    local dir=$1
    local extra_args=${2:-}
    
    echo "Configuring $dir..."
    if ! cmake . $extra_args; then
        echo "CMAKE configuration failed for $dir"
        exit 1
    fi
}

# Function to handle repository setup with cleanup
setup_repo() {
    local repo_url=$1
    local dir_name=$2
    
    if [ -d "$dir_name" ]; then
        echo "Removing existing $dir_name directory for clean install..."
        rm -rf "$dir_name"
    fi
    
    echo "Cloning $dir_name..."
    if ! git clone "$repo_url" "$dir_name"; then
        echo "Failed to clone $dir_name"
        exit 1
    fi
}

# Build the source dependencies (extra-cmake-modules, layer-shell-qt). They link
# against the Qt from aqt, so they must be built after setup.py installed it; the
# CI images do both in Tools/docker/bake_toolchain.sh.
build_source_deps() {
    # Get project root and validate directory structure
    local project_root=$(get_project_root)
    cd "$project_root"

    # Navigate to ThirdParty directory
    if [ ! -d "ThirdParty" ]; then
        mkdir -p ThirdParty
    fi
    cd ThirdParty

    # Install extra-cmake-modules
    echo "Setting up extra-cmake-modules..."
    setup_repo "https://invent.kde.org/frameworks/extra-cmake-modules.git" "extra-cmake-modules"
    cd extra-cmake-modules
    git checkout tags/v6.22.0
    configure_cmake "extra-cmake-modules"
    make
    $SUDO make install
    cd ..

    # Install layer-shell-qt
    # Pinned: HEAD tracks ECM > 6.22 over time; v6.6.5 still works with the
    # ECM v6.22.0 we install above and with our Qt 6.10.x bundle.
    echo "Setting up layer-shell-qt..."
    setup_repo "https://invent.kde.org/plasma/layer-shell-qt.git" "layer-shell-qt"
    cd layer-shell-qt
    git checkout tags/v6.6.5

    # Set up Qt paths
    local QT_DIR="../../../aqt/6.12.0/gcc_64"
    local QT_PATHS="$QT_DIR/bin:$PATH"
    
    # Verify Qt directory exists
    if [ ! -d "$QT_DIR" ]; then
        echo "Error: Qt directory not found at $QT_DIR"
        echo "Please ensure Qt is installed correctly"
        exit 1
    fi
    
    PATH="$QT_PATHS" configure_cmake "layer-shell-qt" "-DCMAKE_PREFIX_PATH=$QT_DIR"
    make
    $SUDO make install
    cd ..

    echo "Installation completed successfully!"
}

# Dispatch based on the requested mode.
case "${1:-}" in
    --system-deps)
        install_system_packages
        ;;
    --all)
        install_system_packages
        build_source_deps
        ;;
    "")
        build_source_deps
        ;;
    *)
        echo "Usage: $0 [--system-deps | --all]"
        echo "  (no argument)   build source deps (ECM, layer-shell-qt)"
        echo "  --system-deps   install distro packages only"
        echo "  --all           install distro packages, then build source deps"
        exit 1
        ;;
esac