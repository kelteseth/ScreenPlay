---
name: build-and-test
description: 'How to build ScreenPlay, read the build result, run the unit tests, find the runtime logs and drive the app with chuck_tester UI tests. Use whenever a change needs compiling or verifying, when asked to build, run tests, check logs or reproduce a bug in the running app, and before reporting any C++ or QML change as done.'
---

# Build, check, test

Build with `Tools/build.py`, the same script CI uses. It loads the MSVC
environment (`vcvars64.bat`) and puts Qt on `PATH`, so you never set up a
compiler shell by hand.

## 1. Build

```bash
uv run Tools/build.py --preset windows-msvc-release --target ScreenPlayApp --log
```

- **Dev presets** (`windows-msvc-{debug,relwithdebinfo,release}`,
  `windows-clang-*`, `linux-gcc-*`, `linux-clang-*`, `mac-clang-*`) build
  incrementally. They configure only when the build dir has no
  `CMakeCache.txt` yet, and never clean, install or zip.
- **Never use a `*-deploy-release` preset** unless asked. That is the release
  path: it deletes the whole `Build/` folder, then builds, installs and zips.
- Default to `windows-msvc-release` (`Build/MSVC_Release`). The UI test harness
  looks for `ScreenPlayApp` there first.
- `--log` tees all cmake output to `<build dir>/build.log` (or `--log <path>`),
  keeps ninja's `[n/N]` progress lines out of the console, and prints a
  deduplicated summary with errors first. The summary is also saved as
  `<build dir>/build_diagnostics.md`. **Read the summary, not `build.log`.** Grep
  the log only for the context around one specific error.
- Third-party, Qt and SDK paths are hidden from the summary and counted. To see
  them, or to re-parse a log: `uv run Tools/build_output_parser.py -f <log> --all`.
- Exit code 0 means the build succeeded.

**Two things break a build that aren't the code:**

- `LNK1104 cannot open file ...ScreenPlayApp.exe`: the app is running and the
  exe is locked. It may be the developer's own instance, so don't kill it. Say
  so, and build a library target (`ScreenPlayLib`) to check compilation instead.
- VS Code building the same dir at the same time: ninja holds a lock. Wait for
  it to finish.

**Build the narrowest target that covers the change**:

| Target | Covers |
|---|---|
| `ScreenPlayLib` | The manager's C++ and QML (fast compile check) |
| `ScreenPlayApp` | The manager executable (needed before UI tests) |
| `ScreenPlayCoreLib`, `ScreenPlaySDKLib` | Shared core, IPC client |
| `SPWallpaper`, `SPWidget` | The wallpaper and widget child-process executables |
| `ScreenPlayGodotWallpaper` | The Godot GDExtension (Qt-free IPC code lands here) |
| `tst_<name>` | One unit test. Tests are not part of the default build |
| `screenplay_tests` | All unit tests |

Build with no `--target` only when the change touches shared headers across modules.

A clean build is not verification. A **QML** change only proves itself when the
app runs (step 4). qmlcachegen warnings in the summary (`[unqualified]`,
`[missing-property]`) are worth reading, because they are the compile-time
signal for QML.

## 2. Unit tests

The `tst_*` executables are Qt Test programs. **They are not registered with
ctest** (`ctest -N` lists 0 tests), so run them directly. They are GUI-subsystem
executables and print nothing to the console, so write the results to a file:

```bash
cd Build/MSVC_Release/ScreenPlay
PATH="$(cd ../../../../aqt/6.12.0/msvc2022_64/bin && pwd):$PATH" \
    ./tst_timeline.exe -o "$TMP/tst_timeline.txt,txt"; echo "rc=$?"
tail -3 "$TMP/tst_timeline.txt"
```

- The exit code is the number of failed test functions. `rc=0` means pass.
- Append a function name to run just that one: `./tst_timeline.exe addTimeline_valid -o ...`.
- Targets: `tst_timeline`, `tst_sdk`, `tst_external_process`, `tst_ScreenPlay`,
  `tst_ScreenPlayGui`, `tst_GifOptimizer`, `tst_VideoImport`, `tst_contentusagestore`, `tst_installedcontentmigrator`, `tst_installedlistfilter` (in `ScreenPlay/`),
  plus `tst_ScreenPlayShader`, `tst_ScreenPlaySysInfo`, `tst_ScreenPlayIntegrations`
  in their module dirs.
- An IPC/SDK change runs `tst_sdk`. A timeline change runs `tst_timeline`. A
  process-lifecycle change runs `tst_external_process`.

## 3. Runtime logs

The manager writes the only log file. Wallpapers and widgets have none:

- **Windows/Linux:** `%TEMP%/ScreenPlay/Logs/` (`$TMP/ScreenPlay/Logs/` in bash)
- **macOS:** `<CacheLocation>/Logs/`

```
<yy-MM-dd>-ScreenPlay-<n>.log
```

```bash
ls -t "$TMP/ScreenPlay/Logs" | head
```

Wallpaper and widget output is in that file, tagged `[<title> <appID>]`. It
arrives as `redirectedLog` frames while the SDK connection is up, and through
stderr before it exists or after it is gone, so a wallpaper that "silently
vanishes" is in there too. Run on their own they log to the console.

Deploy builds log no debug messages. Settings → "Detailed logs" turns them on
(wallpapers and widgets pick it up on their next start), and so does
`QT_LOGGING_RULES`.

## 4. UI tests with chuck_tester

The suites live in `ScreenPlay/tests/ui/python` (own `pyproject.toml`, chuck from
the submodule). **Rebuild `ScreenPlayApp` first.** The harness runs whatever exe
is on disk.

```bash
cd ScreenPlay/tests/ui/python
uv run pytest test_app_basic.py -q                  # one file
uv run pytest test_timeline_basic.py -k duplicate_position -q   # one test
```

The `harness_port` fixture in `conftest.py`:

- finds `ScreenPlayApp` under `Build/MSVC_Release`, then `Build/MSVC_Debug`
  (override with `SCREENPLAY_APP=<path>`),
- puts the Qt bin dir from `CMakeCache.txt` on `PATH`,
- starts it with `--tester-port=<free port> --isolated-appdata`,
- wipes the sandboxed `profiles.json` so each test starts from first-run state.

**Always pass `--isolated-appdata` when you launch the app yourself.** Without
it, the run reads and overwrites the developer's real wallpaper profile.

For live validation while developing — poke at the running app, not a formal
test — launch it like the fixture does and connect with `ChuckClient`. The
generic loop is in the `chuck-testing` skill. Its `tools/build.py` step belongs
to the chuck repo, so use `Tools/build.py` as in step 1 instead. When a test breaks after a UI
change, use `chuck-repair`; for screenshots, `chuck-visual`.

## Rule: every new feature ships with a chuck test

- **A new user-facing feature gets at least one chuck test for its main flow,
  in the same MR.** Not every edge case, just the path a user takes, asserted
  on real state (`manager_state()` in `helpers.py`), not only on what is visible.
- **A fixed user-visible bug gets a regression test** that fails on the old
  code. `test_timeline_fixes.py` is the pattern: one test per bug, named after
  the behaviour.
- Every QML item a test touches gets an `objectName`. Add it with the feature,
  not later.
- Exempt, with a note in the MR saying why:
  - pure internals, which a `tst_*` target covers instead,
  - flows that need a live Steam session,
  - visual-only polish, where a `chuck-visual` screenshot is optional.

### Coverage map

Update this table when a suite is added. A feature that touches a **Gap** row
closes it.

| Area | Suite | State |
|---|---|---|
| Navigation, every tab opens | `test_app_basic.py` | Covered |
| Installed grid, item drawer | `test_app_basic.py` | Covered, but clicks off-screen items: needs a scroll-into-view helper (or select the matching filter tab first). Breaks every drawer/timeline test once the example videos sort below the fold |
| Start / stop-all wallpaper | `test_app_basic.py` | Covered |
| Shipped example content, not removable | `test_example_content.py` | Covered |
| Timeline edit, delete, boundaries, scheduling | `test_timeline_*.py` | Covered |
| **Profile restore after restart** (wallpapers + widgets come back) | — | **Gap**, needs a restart fixture that keeps `profiles.json` |
| Widgets: start, edit mode, Finish saves, Close All | `test_widgets.py` | Covered, including Close All removing widgets from `profiles.json`. Move/resize/close-one happen in the widget's own process window, which chuck can't drive |
| Example widgets start and load their QML without errors (all 20 shipped widgets) | `test_example_widgets.py` | Covered inside each widget process (fade-in only happens once main.qml loaded), plus a screenshot per widget and a log scan. What the widget shows is not asserted |
| Widget corner radius setting: saved and applied live | `test_widget_corners.py` | Covered, inside the widget process |
| Widget edit chrome concentric with the corner radius | `test_widget_chrome.py` | Covered, inside the widget process; saves screenshots |
| Widget theme: shared background, live Dark/Light switch | `test_widget_theme.py` | Covered, inside the widget processes; saves screenshots of each theme |
| App theme: System follows the OS colour scheme live, a fixed theme ignores it | `test_app_theme.py` | Covered, by switching `QStyleHints.colorScheme`. How each page looks in the light theme is not asserted |
| HTML wallpaper settings reach the page | `test_html_wallpaper_settings.py` | Covered, inside the wallpaper process |
| Wallpaper window reachable, QML wallpaper loads | `test_wallpaper_tester.py` | Covered (QML wallpaper). Godot: none, it cannot link Qt |
| **Wallpaper process crash** → manager state and UI recover | — | **Gap** |
| Content edit popup: hidden for examples, Save writes title, Cancel changes nothing, settings list: ranges, every type, invalid values, Godot | `test_content_edit.py` | Covered, on a temp copy (`user_content_harness`). Preview capture not covered (visual) |
| Error popup: copy messages to the clipboard | `test_error_popup.py` | Covered (Windows, overwrites the clipboard) |
| Installed filter tabs | `test_installed_filters.py` | Covered. Search field: Gap |
| Favorites, Favorites on top, Last used / Most used sort, moving instead of rebuilding, play history, restart | `test_installed_sorting.py`, `tst_contentusagestore`, `tst_installedlistfilter` | Covered |
| Settings persist across restart (INI) | — | Gap |
| Create wizard: import a video → appears in Installed | — | Gap (slow, needs ffmpeg) |
| Monitor selection with several monitors | — | Gap (use the mock monitor list in `monitorlistmodel.cpp`) |
| Local and Workshop badges in Installed | `test_content_folders.py` | Covered |
| Own Workshop copy: find, create, metadata | `tst_ownworkshopcopy` | Covered. Publishing an update needs a live Steam session: Exempt |
| Workshop, Community | — | Exempt (Steam / network) |

### Driving widget and wallpaper windows

Widgets and wallpapers run in their own processes. When the manager runs
under chuck, it gives each one a tester server of its own, so a test can
connect a second `ChuckClient` to that window:

```python
from helpers import child_client, wallpaper_tester_port, widget_tester_port

port = await widget_tester_port(app, "widget_calendar")  # or wallpaper_tester_port(app, 0)
async with child_client(port) as widget:
    await widget.wait("widgetRoot", property="opacity", value=1)  # fade-in done
    await widget.screenshot(save_to=tmp_path / "calendar.png")
```

A widget can also run **without the app**: `standalone_widget(folder, settings)`
from `helpers.py` starts `SPWidget --standalone --settings <json>` with its own
tester port and a test account scope, and yields the client. It starts in
well under a second, so prefer it for anything that only concerns the
widget's own content (`test_widget_world_clock.py` has an example). To poke
at a widget by hand, against the real accounts:
`uv run Tools/run_widget.py widget_home_assistant --set entities='["light.desk"]' --tester-port 47123`.

The app runs widgets from `Build/<preset>/ScreenPlay/Content`, which the
`ScreenPlayContent` target copies from `Content/` on every build, even when
linking the locked `ScreenPlayApp` fails.

Host items: `widgetRoot`, `widgetPlate`, `widgetContent`, `widgetChrome`,
`widgetNav`, `widgetCloseButton`, `widgetResizeGrip` (widget);
`wallpaperRoot`, `wallpaperLoader` (wallpaper). Wait for `widgetRoot` opacity
1 before a screenshot, or it catches the fade-in. Godot wallpapers have no
tester. If something is missing for this, fix it in `ThirdParty/chuck_tester`
rather than working around it in the test.

## When a test fails: baseline before blame

Before you attribute a failure to your change, run the same test on the
committed code:

```bash
git stash push -- <changed files>
uv run Tools/build.py --preset windows-msvc-release --target <target> --log
# rerun the test
git stash pop
# rebuild again so the binary matches the working tree
```

If it fails on the baseline too, it is pre-existing. Report it as such, with
the error, and don't "fix" it inside an unrelated change.

## Order

For a C++ change: format (`uv run Tools/check_format_cpp.py`) → build →
relevant `tst_*` → UI suite if the change is user-visible. For QML: format →
build `ScreenPlayApp` → UI suite or a live chuck check. Report what you ran and
what it printed. "It builds" is not "it works".

**Run only the tests that cover what you changed**, not whole files or the
whole suite. Each UI test starts its own app process, so a broad run costs
minutes and tells you nothing extra. Pick tests with `-k`:
`uv run pytest test_accounts.py -k open_accounts -q`. If no test touches the
change, check it live with chuck instead. Run the broad suite only when asked.

The build links `ScreenPlayApp.exe`, which fails with `LNK1104` while the app
is open. Tests then run the old exe, so their result says nothing about the
change. Ask the user to close the app first.
