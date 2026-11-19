# Tools — build & dev scripts

Python tooling for ScreenPlay. Managed with **`uv`** (deps in the root
`pyproject.toml`); run scripts as `uv run Tools/<script>.py`. `requires-python
>= 3.10`. Every script carries the SPDX license header.

## Setup & build

| Script | Purpose |
|---|---|
| `setup.py` | One-time environment setup: fetch Qt via `aqtinstall`, ffmpeg, vcpkg deps, Godot. `--skip-aqt` skips the Qt step, `--no-debug-symbols` fetches Qt without its debug symbols or sources (what CI uses — saves several GB), `--verify-qt` re-hashes the install. The Linux CI images run it, and `setup_linux.sh`, at image build time (`docker/bake_toolchain.sh`); jobs link the results in with `docker/link_baked_deps.sh`. Rich TUI output. Cross-platform. |
| `setup_linux.sh` | Linux-only prerequisite step (Ubuntu, Fedora, Arch/CachyOS). No flag: clones and builds the third-party dependencies. `--system-deps`: installs the distro packages only (the maintained list; the CI images in `docker/` bake it in). `--all`: both, for a first-time setup. Run before `setup.py` on Linux. |
| `setup_windows.ps1` | Windows prerequisite step via winget: Git, CMake, Ninja, uv, ccache, LLVM (clang-format, clang-cl), and Visual Studio 2026 Community with the C++ workload unless a 2022 or 2026 Community install exists (older versions are not supported). Skips installed packages. Run before `setup.py` on Windows. |
| `setup_mac.sh` | macOS prerequisite step via Homebrew: CMake, Ninja, ccache, Git, uv, clang-format, pkg-config. Starts the Xcode Command Line Tools installer if they are missing. Run before `setup.py` on macOS. |
| `docker/build_images.sh` | Builds the Linux CI images from `docker/Dockerfile.*`. CI runs it in the `linux_ci_images` job; locally it reproduces the CI build environment. |
| `build.py --preset <name>` | Deploy presets (`*-deploy-release`, what CI runs): **delete `Build/`**, then configure, build, install and zip; version from the latest git tag. Dev presets: incremental build, configure only if unconfigured, never clean. `--target <t>...` (dev only) builds just those targets; `--log [path]` tees output to `<build dir>/build.log` and prints a parsed summary. Loads the MSVC env and Qt `PATH` itself. |
| `run_widget.py <folder>` | Runs one widget from `Content/` on its own, without the ScreenPlay app (`SPWidget --standalone`). `--set key=value` passes its settings (JSON values are parsed), `--tester-port` lets chuck drive it, `--log-rules` sets `QT_LOGGING_RULES` (e.g. `screenplay.integrations.homeassistant.traffic.debug=true` for the Home Assistant traffic), `--accounts-scope` keeps it off the real accounts. Uses the newest build that has SPWidget. |
| `build_output_parser.py` | Parser behind `build.py --log`: turns a log into deduplicated, errors-first markdown (`build_diagnostics.md`). Standalone: `-f <log> [--all] [--json]`. |
| `update_translations.py` | Runs `lupdate` over `ScreenPlay/`, `ScreenPlayCore/` and `ScreenPlayWorkshop/` into `ScreenPlay/translations/*.ts` (`ScreenPlay_en.ts` gets only the plural strings). Run it after adding or changing a `qsTr()`/`tr()` string. |
| `translation_json.py` | `export <lang> <file>` / `import <lang> <files>` move the strings of one language between its `.ts` and JSON; `check [<lang>...]` reports untranslated strings and broken placeholders, tags, URLs or line breaks. See the `translation` skill. |
| `build_godot.py`, `setup_godot.py` | Godot native wrapper build / setup. |
| `download_ffmpeg.py`, `download_util.py` | Streaming downloads with real progress bars and a proper User-Agent (raw `urllib` is blocked by bot protection). |
| `build_and_publish_steam.py`, `ci_release.py` | CI/release automation — normally only run in CI. |

## Pre-commit checks — run these before committing

The format checks **reformat files in place by default**; pass `--check` (or
`-c`) to only verify without writing, and `--stage-only` (`-s`) to limit to
git-staged files.

```bash
uv run Tools/check_format_cpp.py       # clang-format C/C++
uv run Tools/check_format_qml.py       # qmlformat QML
uv run Tools/check_format_cmake.py     # cmake-format
uv run Tools/check_license_header.py   # verify SPDX header on every source file
uv run Tools/check_moc_includes.py     # verify each QObject .cpp #includes its moc
```

- `check_moc_includes.py -a` / `--addinclude` inserts the missing
  `#include "moc_*.cpp"` automatically instead of only reporting.
- `check_license_header.py` expects the header in the first or second line:
  `SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only`.
- Shared helpers live in `format_util.py`, `execute_util.py`, `rich_console.py`,
  `util.py` — reuse them rather than re-implementing file discovery, threaded
  execution, or console output.
