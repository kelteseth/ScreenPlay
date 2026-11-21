# ScreenPlay

Cross-platform (Windows / macOS / Linux) app for **video wallpapers & widgets**,
written in **modern C++23 / Qt 6 / QML**. Hosted on GitLab
(`kelteseth/ScreenPlay`); dual-licensed **AGPL-3.0-only OR a commercial license**
(`LicenseRef-EliasSteurerTachiom`).

> The git repository root is `C:\Code\cpp\ScreenPlay\ScreenPlay` (the outer
> `C:\Code\cpp\ScreenPlay` is not a repo). Run git/glab/cmake from the inner path.

## Architecture

ScreenPlay is a **multi-process** app: a manager GUI launches separate wallpaper
and widget processes and talks to them over an SDK/IPC channel.

| Module | Role |
|---|---|
| `ScreenPlay/` | Main manager GUI (the app the user opens); timeline, monitors, settings, `main.cpp`, `App` singleton |
| `ScreenPlayCore/` | Shared C++/QML core, QML module `ScreenPlayCore` (commonly imported `as SPCore`): icons, `MaterialGridView`, reusable components, `Util`. Also the Qt-free IPC frame reassembly lib |
| `ScreenPlaySDK/` | Wallpaper/widget ↔ manager IPC (`ScreenPlaySDK`, `SDKConnection`) |
| `ScreenPlayWallpaper/` | The wallpaper render process — video / QML / HTML / GIF / Godot backends |
| `ScreenPlayWidget/` | The widget render process |
| `ScreenPlayWorkshop/` | Steam Workshop browse/upload/profile (`SteamSDK`, `steam_appid.txt`) |
| `ScreenPlaySysInfo/` | QML module for local machine info: CPU, RAM, GPU, battery, Wi-Fi, now playing, audio spectrum |
| `ScreenPlayIntegrations/` | QML module for the services widgets talk to: Weather (open-meteo), Twitch, Home Assistant, Bambu Lab printers, FRITZ!Box (TR-064, and a SIP phone on libre), the accounts and the phone's microphone and speaker |
| `ScreenPlayShader/` | Bundled shader effect module |
| `Tools/` | Python build & dev tooling — see `Tools/AGENTS.md` |
| `ThirdParty/` | Vendored / submoduled deps (Steam, Godot, ffmpeg, QArchive, qqcoro, chuck_tester) |

`ScreenPlayCore/`, `ScreenPlaySDK/`, `ScreenPlayWallpaper/`, and
`ScreenPlayWorkshop/` each have their own `AGENTS.md` with the module's
architecture and traps — read it before working in that module.

## Build

Prerequisites are installed by the setup scripts: Qt (via `aqtinstall` into
`../aqt/6.12.0/msvc2022_64`), vcpkg dependencies, ffmpeg, and optionally Godot.
Python tooling is managed with **`uv`** (`pyproject.toml` + `uv.lock`).

```bash
uv run Tools/setup.py                      # one-time: fetch Qt, ffmpeg, deps
cmake --preset windows-msvc-debug          # configure  (Build/MSVC_Debug/)
cmake --build --preset windows-msvc-debug  # build
```

From a terminal (or as an agent), use the script instead — it loads the MSVC
environment itself, builds only what you name, and summarises errors:

```bash
uv run Tools/build.py --preset windows-msvc-release --target ScreenPlayApp --log
```

Install the build tools once before `setup.py`: on **Windows**
`powershell -ExecutionPolicy Bypass -File Tools\setup_windows.ps1` (winget), on
**macOS** `Tools/setup_mac.sh` (Homebrew).

If `ccache` is on `PATH` (both setup scripts install it; `apt install ccache` on
Linux), CMake uses it automatically. Turn it off with
`-DSCREENPLAY_CCACHE=OFF`.

On **Linux** (Ubuntu, Fedora, Arch or CachyOS), run `Tools/setup_linux.sh --all` once: it
installs the distro packages (the maintained list, also baked into the CI
images) and builds the third-party dependencies. Without `libpipewire-0.3-dev`
the audio visualizer silently builds a stub. Then run `uv run Tools/setup.py`
for Qt/ffmpeg and use the `linux-*` CMake presets.

CMake presets live under `CMake/Platform/<OS>/`. Common Windows presets:
`windows-msvc-debug`, `windows-msvc-relwithdebinfo`, `windows-msvc-release`,
`windows-clang-{debug,profile,release}`, and `windows-deploy-release` (Steam +
deploy, tests off). All dev presets inherit `config-develop`.

For a packaged/deploy build use the wrapper, which drives the deploy preset and
versioning from the latest git tag:

```bash
uv run Tools/build.py --preset windows-deploy-release
```

## Testing

- **Unit tests** — `tst_*` targets (e.g. `tst_timeline`, `tst_external_process`,
  `tst_sdk`, `tst_GifOptimizer`) built when `SCREENPLAY_TESTS=ON` (on for dev
  presets). They are not registered with ctest; run the executables directly
  (see the `build-and-test` skill).
- Pass `--isolated-appdata` to sandbox `profiles.json`/logs to Qt test-mode dirs
  so a test run never destroys the user's real profile.
- **UI / integration tests** use the **chuck_tester** framework (WebSocket UI
  automation, `--tester-port`; Python suites under `ScreenPlay/tests/ui/python`).
  See the `chuck-testing`, `chuck-repair`, `chuck-visual`, and
  `tester-integration` skills.

## Conventions

- **Every** C/C++/QML/CMake/Python source file starts with the SPDX header:
  `SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only`
  (comment-style per language). Checked by `Tools/check_license_header.py`.
- Formatting: `clang-format` (C++), `qmlformat` (QML), `cmake-format` (CMake).
  Run the checks in `Tools/` before committing — see `Tools/AGENTS.md`.
- QML: this repo uses Qt 6 conventions (no import version numbers, `SPCore`
  module, `Layout.*` sizing). The Qt skills below enforce these.
- **No raw hex colour codes** (`"#24292f"`) in new or changed QML. Take the
  colour from the theme (`Material.foreground`, `Material.background`,
  `Material.color(Material.Grey, Material.Shade700)`, ...) so it follows light
  and dark mode. A colour the theme does not have, like a brand colour, goes
  into the `Colors` singleton (`ScreenPlayCore/qml/Colors.qml`) and is used
  from there. That file is the only place for colour codes. A shade over an
  image is `Qt.alpha("black", 0.6)`, and an empty gradient end is
  `"transparent"`. Content templates, test harnesses and `Content/` examples
  are standalone projects and keep their own colours.
- C++: the `cpp-style` skill holds the full conventions. It describes the code
  as it actually is — Qt containers, `QObject* parent`, `auto` by judgement —
  and has no blanket "always X" rules. Load it before writing or reviewing C++.
- **Comments: only for non-obvious *why*** — a real gotcha, workaround, or
  subtle constraint the next reader can't infer from the code. Do **not** add
  comments that restate what the code does, narrate obvious intent, or explain
  standard API usage. When in doubt, leave it out. Prefer clear names over a
  comment.
- Changelogs follow a strict user-facing / net-effect convention — see
  `Docs/Changelogs/AGENTS.md` and the `changelog` skill.

## Branches

Name every branch `<category>/<short-kebab-name>`, branched off `master`:

| Prefix | For |
|---|---|
| `feature/` | New features and larger changes |
| `fix/` | Bug fixes |
| `ci/` | CI, build tooling and the Linux CI images |

These prefixes are protected branches on GitLab (push: maintainers only). That
is what lets their pipelines run `linux_ci_images`, which builds
`Tools/docker/Dockerfile.*` on the runner host through a shell runner that only
takes protected refs, and pushes them to the project's container registry. A branch outside these prefixes still builds, but against
whatever images the last protected pipeline left behind, so a change to the
Dockerfiles or the `setup_linux.sh` package list is never tested there. Never
create a branch outside them.

## Commits

- **Before committing, check the changelog is up to date.** Use `glab` to find
  which MR the current branch belongs to
  (`glab mr list --source-branch "$(git branch --show-current)"`), then verify
  that MR's section in `Docs/Changelogs/<year>/Changelog.md` covers the change
  being committed — add a new entry or amend the existing one as needed (follow
  `Docs/Changelogs/AGENTS.md`). Don't commit code changes with a stale changelog.
  Also check the MR description still reads soundly for the change (view it
  with `glab mr view <id>`), and update it if the change makes it stale — the
  `changelog` skill describes its shape.
- **Run the format checks before committing.** CI's `check` stage fails on
  unformatted code — it runs `check_format_cmake.py`, `check_format_cpp.py`, and
  `check_format_qml.py` with `--check` (clang-format 22). Run them locally first (see
  `Tools/AGENTS.md`) so the pipeline stays green.
- **Never mention or advertise Claude/AI** in commit messages or PR/MR bodies —
  no `Co-Authored-By: Claude`, no "Generated with…" trailers.
- Use plain, easy language. Short simple subject, lean body, no fuzz.

## Skills available for this repo

- **Qt (Qt Company plugin `qt-development-skills`)** — `qt-qml` (QML best
  practices when writing/refactoring QML), `qt-cpp-review` / `qt-qml-review`
  (lint & deep review), `qt-cpp-docs` / `qt-qml-docs`, `qt-qml-test`,
  `qt-cmake-project`. Prefer these when producing or reviewing Qt C++/QML.
  Also bundles the Qt Documentation MCP for live API lookups.
- **Project skills** — `build-and-test` (how to build, read diagnostics, run
  unit/UI tests and find runtime logs), `cpp-style` (C++ conventions — load before writing or
  reviewing any .h/.cpp), `gitlab-review-mr` (pre-merge review of the current
  branch), `changelog` (Docs/Changelogs), `translation` (UI strings in
  `ScreenPlay/translations`: product glossary, what a string means in context,
  the lupdate / JSON workflow, adding a language), `qml-wallpaper-performance` (GPU
  cost and fps of animated QML content), `chuck-testing` / `chuck-repair` /
  `chuck-visual` / `chuck-mcp-explorer` (integration tests),
  `tester-integration`.
