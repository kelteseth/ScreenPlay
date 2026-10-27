# Changelog 2026

Period: 2026-01-01 – present

---

## [!116](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/116) Godot Wallpaper on macOS

#### New
- **Godot wallpapers on macOS and Linux**: Godot wallpapers used to work on Windows only. They now work on macOS and Linux too. The Godot editor and the exported wallpaper ship inside the app, so there is nothing extra to install ([`9eb90ec2`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9eb90ec2))
- **macOS wallpaper fills the whole screen**: on macOS the wallpaper runs as a proper app with no dock icon and no menu bar, and it now covers the full screen, including the area behind the menu bar ([`51455f3c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/51455f3c), [`4e1d2a78`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4e1d2a78))
- **Godot wallpaper re-exports itself when you change it**: edit a Godot wallpaper file and the next build re-exports it for you. The build log says whether the wallpaper is up to date or will be rebuilt ([`4e1d2a78`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4e1d2a78))
- **macOS tray icons match the menu bar**: on macOS the tray icon and its menu items follow light and dark mode. Other platforms keep the colored icon ([`8857b69d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/8857b69d))
- **Linux AppImage**: ScreenPlay now comes as a single AppImage file for Linux. Download it, make it executable, run it. No install and no extra libraries needed. Works on any Linux distribution ([`9e9a1fc1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9e9a1fc1))
- **Wallpapers fade in from your desktop**: a wallpaper now crossfades from your real desktop background when it starts, instead of flashing black, and fades back out when it stops. Works on Windows, macOS and KDE, and for Godot wallpapers. On macOS it reads the current wallpaper from the system, including dynamic and aerial wallpapers ([`546a63ae`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/546a63ae))

#### Fixed
- **Quit on macOS**: Quit ScreenPlay, Cmd+Q and Quit in the dock closed the app but left every wallpaper running. They now close all wallpapers and widgets first ([`b040b568`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/b040b568))
- **Godot wallpapers start more reliably**: the wallpaper now waits for the Godot process to be ready instead of using a fixed timer ([`66b3d300`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/66b3d300))
- **macOS release build**: fixed code signing and install paths for the macOS release build, including the bundled Godot editor and wallpaper ([`663bfd9b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/663bfd9b), [`feaa6ce3`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/feaa6ce3))
- **macOS ffmpeg**: ffmpeg and ffprobe now run natively on Apple Silicon and Intel Macs, so video import no longer needs Rosetta. They were also sometimes not marked as executable after unpacking ([`94c0fa23`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/94c0fa23), [`eb1c8e57`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/eb1c8e57))
- **WebM and MKV video import**: imported WebM and MKV videos lost their sound. The audio is kept now, and large MKV/WebM files are checked much faster before import ([`8c78d322`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/8c78d322))

#### Removed
- **X11 wallpapers on Linux**: wallpapers now need Wayland. X11 desktops are no longer supported. On X11 the wallpaper does not start and prints a clear message why ([`9e9a1fc1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9e9a1fc1))

#### Build & dependencies
- **Windows Godot crash**: fixed a crash when a Godot wallpaper started on Windows. A build setting did not match Godot and could corrupt memory. The Godot plugin is built to match Godot now ([`416d278e`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/416d278e), [`d869c90f`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d869c90f))
- **Godot install check**: `setup_godot.py` now checks for the real Godot editor instead of just a folder name, so a broken cache no longer skips the download ([`d869c90f`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d869c90f))
- **Linux ffmpeg**: the Linux build ships its own ffmpeg now, like Windows and macOS, so it no longer needs ffmpeg installed on the system. The release preset and desktop files for the AppImage are set up too ([`9e9a1fc1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9e9a1fc1))
- **Linux CI**: the Linux CI builds the AppImage, uploads it as a download, and attaches it to tagged releases ([`9e9a1fc1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9e9a1fc1))

---

## [!113](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/113) Steam Workshop UI Overhaul — Endless Scrolling, Upload Rewrite & Profile Improvements
#### New

**Workshop — Upload**
- New `SteamUploadView.qml` replacing `UploadProject.qml` with 2-column grid layout, compact item heights, progress page, and items capped at 800 px width ([`3ccecccc`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/3ccecccc))
- `InstalledListFilter` to hide already-published items from the upload list
- Sorting by name/date with ascending/descending toggle
- Update existing workshop content instead of only creating new items ([`e4968b98`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/e4968b98))
- Upload completion fireworks celebration ([`8f0c1322`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/8f0c1322))

**Workshop — Browse**
- Endless scrolling via `loadNextPage()` with `hasMore`/`isLoading` state ([`42ba6a60`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/42ba6a60))
- Gold shine effect on new content ([`7b5c5e2c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7b5c5e2c))
- Clickable creator name to filter by author ([`41168ee2`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/41168ee2))
- Video preview fallback via `QtMultimedia` in `WorkshopItem`
- Sidebar subscribe UX and tag empty-state improvements ([`23b78231`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/23b78231))
- UGC query builder (`ugcquerybuilder.h`) for type-safe Steam queries ([`588d44ca`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/588d44ca))

**Workshop — Profile**
- Dedicated `SteamProfileWorkshopItem` detail page with back-button navigation ([`6fd7375e`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/6fd7375e), [`9aaf7568`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9aaf7568))
- Endless scrolling with loading/end-of-list footer and empty state
- List type and sort order combo boxes (Your Uploads / Subscribed / Favorites)
- `isOwnItem` flag to distinguish own vs. subscribed/favorited items
- Stats section showing workshop content statistics
- Keyboard (Escape) and mouse back-button navigation

**Video import & previews**
- Video import pipeline overhaul — 16:9 crop, single-pass CRF, preview improvements ([`983da1fe`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/983da1fe))
- NSFW (🔞) and Anime (🌸) toggle switches on video import with tooltip hints — saved as tags in `project.json`
- GifOptimizer — adaptive two-phase GIF encoder for Steam 1 MB preview limit ([`d8b69d9b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d8b69d9b))
- GIF wallpaper preview extraction on import ([`7e438315`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7e438315))
- GIF wallpaper preview fallback and MSVC 18 support ([`050f786f`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/050f786f))
- MJPEG video codec enum, H265 string-to-enum mapping fix ([`016994a9`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/016994a9))
- Video info panel, preview player, codec selection QML improvements ([`7c7ff87b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7c7ff87b))
- AV1 test content (shapes wallpaper) and LFS tracking for `.mkv` files ([`7da67080`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7da67080))

**Shared components**
- `MaterialGridView` — reusable grid with scroll defaults and remove/displaced transitions ([`df0c17d8`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/df0c17d8))
- `MaterialListView` — reusable list with matching scroll defaults and transitions ([`81006d3d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/81006d3d))
- `ImageBlurContainer` — reusable blurred header background ([`d3cacb61`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d3cacb61))
- `FireworksEffect` — particle fireworks component (MIT, based on [Partycles](https://jonathanleane.github.io/partycles/))
- All app icons consolidated into `ScreenPlayCore/assets/icons/` (60+ SVGs) ([`760e47c1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/760e47c1))
- Brand icons (Bluesky, GitHub, GitLab, Reddit, Twitch) and Font Awesome icons added
- `SteamAsyncCall`, `SteamTagArray`, `WorkshopItemDetail` helpers for Steam API
- `testhelper.h` added to `ScreenPlayCore` for shared test utilities
- Controls config for Godot wallpapers ([`be932d14`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/be932d14))

**Tests**
- Workshop upload test ([`96f82efc`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/96f82efc))
- Video import and GIF optimizer test suites ([`6e7ed9a9`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/6e7ed9a9))

#### Fixed

**Workshop**
- `workshopid` parsing — use `toVariant()` instead of `toInt()` for uint64 Steam IDs
- `SteamWorkshopView` extra `Flickable` wrapper caused Qt to render all items at once and broke endless scrolling ([`c14ac273`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c14ac273))
- Workshop list not cleared before a new request ([`2c71d8b0`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2c71d8b0))
- Steam account profile image not loading ([`834ff988`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/834ff988))
- Sidebar vote tooltip fixed using `HoverHandler` ([`23b78231`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/23b78231))
- Upload button not enabling — fixed via `selectionCount` property
- Upload silently proceeding with invalid UGC update handle ([`a54327cc`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/a54327cc))
- Missing `break` in `submitItemUpdateStatus` switch causing fall-through ([`0f36a7ff`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/0f36a7ff))
- Crash in signal dispatch when upload list is cleared mid-emission ([`8f483ca6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/8f483ca6))
- Workshop restore auto-clear and `dataChanged` scoped to single row ([`fa363faa`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/fa363faa))
- `SteamProfile` items loaded on `Component.onCompleted` instead of `StackView.onActivated` to avoid reloading on back-navigation
- File system watcher missing workshop downloads ([`7b5c5e2c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7b5c5e2c))
- Download button stuck on "Downloading…" after item was installed ([`c011130f`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c011130f))
- Crash on shutdown when sub-objects outlived `SteamAPI_Shutdown` ([`82543bb8`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/82543bb8))

**Video import**
- Imported video not appearing when using NoConversion — wrong file extension written to `project.json` ([`2813080a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2813080a))
- Import could fail on videos with unusual frame rates (division by zero) ([`a8c522d6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/a8c522d6))

**UI & rendering**
- Image stretching fixed with `PreserveAspectCrop`
- Background blur during scrolling and `StackView` navigation ([`c36fd08d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c36fd08d))
- Icon colour inconsistencies ([`22a217c9`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/22a217c9))
- Prevent duplicate page pushes in `ScreenPlayMain`

**Build & paths**
- Example content directory not found in dev builds — now uses `SCREENPLAY_SOURCE_DIR` for dev and exe-relative paths for deploy ([`32481236`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/32481236))

**C++ correctness**
- `QAbstractListModel` mutations on background thread in `loadInstalledContent` ([`2cbaaed8`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2cbaaed8))
- Incorrect C-style includes for `cstring` and `stdlib.h` ([`d3c6d424`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d3c6d424))
- Godot export for debug builds ([`44ff68fb`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/44ff68fb))

#### Removed
- **`UploadProject.qml`** — replaced by `SteamUploadView.qml`
- **`WorkshopInstalled.qml`**
- **`InstalledItem.qml`** and **`InstalledItemImage.qml`** from Workshop (consolidated)
- **`Background.qml`** from `ScreenPlayCore/qml`
- **`MultiEffect` blur** and downloading/installed states from `WorkshopItem`
- **Duplicate remove/displaced transitions** from `InstalledView` (moved into `MaterialGridView`)
- **`SteamApiWrapper`** — replaced by `SteamAsyncCall` and split sub-objects

#### Changed

**Workshop refactoring**
- `SteamWorkshopStartPage.qml` → renamed to `SteamWorkshopView.qml`
- `SteamWorkshop` god-class split into `SteamWorkshopSearch`, `SteamWorkshopProfile`, `SteamWorkshopItemOps` sub-objects ([`be8a38c5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/be8a38c5))
- `ScreenPlayWorkshop` refactored — reduced Steam API boilerplate and improved type safety ([`2aa56401`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2aa56401))
- Steamworks `SteamAPI_Init` and `SteamAPI_RestartAppIfNecessary` failure modes documented inline at the call site so future debugging does not require chasing the SDK reference ([`ccad7257`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/ccad7257))
- Sidebar refactored to use a single unified struct ([`e450ae9c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/e450ae9c))
- `SteamWorkshopView` converted from `Flickable` + `GridView` to a pure `GridView` ([`c14ac273`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c14ac273))
- `SteamProfile` rewritten with `MaterialGridView` and header section matching browse layout
- `UploadProjectBigItem`/`UploadProjectItem` revised with compact layout and `PreserveAspectCrop`
- Delete workshop item dialog stays open with spinner during Steam API call; closes only on success
- Workshop item detail page coerces `publishedFileID` to `String` to avoid JS float precision loss for 64-bit IDs

**UI & data model**
- `SteamWorkshopItem` animations aligned with `InstalledView` card style ([`96d922d0`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/96d922d0))
- `TypeString`, `LastModified`, `IsOnWorkshop` roles added to `InstalledListModel`
- `installedListFilter` property exposed on `ScreenPlayWorkshop`
- `ScreenPlayCore` module alias defaulted to `SPCore`
- Icons moved into `ScreenPlayCore` module ([`760e47c1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/760e47c1))
- Sidebar background blur revised ([`c36fd08d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c36fd08d))
- Endless scroll triggers earlier (2× viewport threshold) for smoother browsing ([`200e2892`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/200e2892))

**Build & dependencies**
- FFmpeg upgraded to 8.1, Windows download switched to full 7z archive ([`3094aa90`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/3094aa90))
- CMake preset inherits reordered so `config-develop` overrides build-type defaults ([`852a6ae1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/852a6ae1))
- vcpkg updated and doctest added ([`2d0f77ad`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2d0f77ad))
- Steamworks SDK updated to v1.64; update procedure documented in `ThirdParty/Steam/SteamSDKUpdate.md` ([`3f164c07`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/3f164c07))
- Sentry CLI updated to 3.2.1 in CI ([`bb5e55b0`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/bb5e55b00ff7c03499fa5a08011976d2971234c4))
- Content folder copied to build directory at build time via `copy_directory_if_different` ([`32481236`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/32481236))
- ffmpeg/ffprobe path resolution centralised in `Util::ffmpegExecutable()` / `ffprobeExecutable()` / `isFFmpegBundled()` — collapses four duplicated `#ifdef` blocks across `create.cpp`, `createimportvideo.cpp`, and `tst_GifOptimizer.cpp` ([`180d129a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/180d129a))
- `Wizards::contentPath()` moved to `Util::bundledExampleContentPath()` so non-Wizards callers can reuse it; per-OS branching converted from `#ifdef` to runtime `QOperatingSystemVersion` ([`60630a1a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/60630a1a))
- `Qt6::Concurrent` added as a `ScreenPlay` target dependency ([`9e4c8f03`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9e4c8f03))

---

## [!114](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/114) Revise Python scripts with Rich TUI and fix downloads

#### New
- **Rich TUI for Python setup scripts** — `setup.py`, `download_ffmpeg.py`, and `setup_godot.py` rewritten with Rich library for cleaner terminal output ([`34b83844`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/34b83844))
- **`rich_console.py`** — shared Rich console singleton
- **`download_util.py`** — centralised HTTP streaming downloads with real byte-level progress bars (fixes ffmpeg downloads blocked by bot protection — switched from `urllib` to `requests` with proper UA header)
- **Setup step failure checking** — each setup step now checks for failure ([`1a563376`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/1a563376))

#### Fixed
- **FFmpeg download** blocked by bot protection (switched to `requests` with proper User-Agent)
- **ECM version** mismatch ([`43e1708a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/43e1708a))

#### Removed
- **Fake progress bar** in `setup.py` that was permanently stuck at 100% — replaced with numbered rule dividers per step
- **Raw ANSI codes** in `execute_util.py` — replaced with Rich markup

#### Changed
- **Qt updated** to 6.10.2 ([`962eb055`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/962eb055))
- **vcpkg, qcoro, and Windows ffmpeg** updated ([`6c0daf96`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/6c0daf96))
- **`rich` and `requests`** added to `pyproject.toml` dependencies

---

## [!115](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/115) Timeline, External Process & SDK Bug Fixes

#### New

**Wallpaper rendering & power**
- Configurable **FPS limit for video and QML/HTML/GIF wallpapers** — a global default plus a per-wallpaper override saved in `profiles.json`. A new `FrameRateLimiter` throttles the scene graph's `UpdateRequest` delivery on an absolute time grid so the average rate is exact and adjustable at runtime (the wallpaper now always uses the "basic" render loop, keeping animations time-correct). Video additionally lowers decode power via `playbackRate = clamp(limit / nativeFps, 0.1, 1.0)`. Editable from a shared `WallpaperFpsControl` in the video and QML/website panels ([`bfc6cc21`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/bfc6cc21))
- **Vulkan and DirectX 12 graphics-API options**, defaulting to Vulkan when a usable driver is present — routed through a shared `ScreenPlay::applyGraphicsApi()` for both the main window and the wallpaper processes. Avoids the D3D11 flip-model DWM independent-flip loss that degraded main-window pacing (144 Hz → ~85 fps on AMD) while a wallpaper is parented under `WorkerW`. `QSG_RHI_BACKEND` always overrides; DX12 is opt-in (Qt WebEngine 6.11 has no D3D12 path, so HTML wallpapers fall back to software there) ([`9fbfeee7`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9fbfeee7))
- **Frame pacing overlay** (Ctrl+Shift+F) — fps, mean/stddev/p99/worst frame time, stutter count, animation-step jitter, graphics API and relevant QSG/D3D env overrides; exposed as `App.frameStats` so tests can assert pacing. Toggling it mirrors the overlay into every connected wallpaper via a new `frameStatsOverlay` SDK message ([`0dc2e4ed`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/0dc2e4ed), [`43d6053d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/43d6053d))
- **Godot volume control** — the native wrapper received `--volume` but never routed it to the audio engine; volume is now applied to Godot's global Master audio bus (0 mutes, otherwise 0..1 mapped to the bus gain in dB) on startup, live change and reload, with a Volume slider added to the Godot panel ([`4a2156f5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4a2156f5))
- **Godot `replace` command parser** — a Godot→Godot timeline switch now swaps the actual scene content (project path + package file) and **crossfades** from the previous frame, instead of only leaking settings through generic top-level keys ([`cd27cc84`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/cd27cc84))
- **Shipped example content shown read-only** in the Installed tab via a new `ContentTypes::ExampleContent` enum (one value per shipped folder). Remove/delete is refused, a user's own copy of a folder wins over the shipped example, and it can be hidden via a "Show example content" setting (default on) ([`e3416ae1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/e3416ae1))

**IPC**
- **`IpcFrameBuffer`** — new Qt-free `ScreenPlayCoreIpcLib` that reassembles brace-matched JSON and legacy `;`-terminated text frames from the raw socket/pipe byte stream for every wallpaper/widget endpoint, including the Godot GDExtension (which cannot link Qt). Fixes silently dropped messages from coalesced writes (`{...}{...}`) and packet-split reads — e.g. `syncAllProperties` settings that never applied ([`d1c791fb`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d1c791fb))

**Refactoring**
- `WallpaperState` extracted as a dedicated `QObject` to consolidate playback state (volume, fillmode, isLooping, playbackRate, current time, muted) previously scattered across `ScreenPlayWallpaper` — restored settings now survive crash-restart correctly ([`4fa35085`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4fa35085))

**Tests**
- **chuck_tester WebSocket UI-automation server** (opt-in via `--tester-port`, also bypasses the single-instance guard) with a Python UI test suite under `ScreenPlay/tests/ui/python` and `objectName` prefixes so multiple `Timeline` instances are addressable ([`463f70a5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/463f70a5))
- `--isolated-appdata` sandboxes `profiles.json`/logs to Qt test-mode dirs so runs never destroy the user's real profile; scheduling tests assert wallpaper rotation via the manager's `runningWallpapers` snapshot instead of pixels ([`e1e2ccd0`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/e1e2ccd0))
- `tst_timeline` — data-driven coverage for `ScreenPlayTimelineManager` (structural invariants, regression coverage for timeline bug fixes) ([`154a4845`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/154a4845))
- `tst_external_process` — widget/wallpaper lifecycle state machine, timer-stop regression for `ScreenPlayWidget::close()`, signal/state coverage ([`154a4845`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/154a4845))
- `tst_sdk` — `SDKConnection` `readyRead` protocol parsing, `sendMessage` round-trip, and `close()` return-value regression coverage ([`979a120c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/979a120c))

**Developer docs**
- `CLAUDE.md` guides for AI-assisted development — a root guide (build, architecture, conventions, testing, skills), a `Tools/` guide (uv scripts + the pre-commit format/license/moc checks), a `Docs/Changelogs/` guide (user-facing / net-effect changelog rules and the MR-description convention), and per-module guides for `ScreenPlayCore`, `ScreenPlaySDK`, `ScreenPlayWallpaper`, and `ScreenPlayWorkshop` documenting each module's architecture and traps ([`032f34d3`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/032f34d3))

#### Fixed

**Timeline**
- Timeline state-machine deadlocks, stale indices and coroutine use-after-free: capturing-lambda `QCoro::QmlTask` coroutines converted to member coroutines taking arguments by value (a lambda's captures die after the first `co_await`, so later access was a dangling read); a wallpaper that fails to start is dropped from its section instead of stranding the rotation in `Failed`; and add/move/remove re-verify the section identifier after suspending ([`56196039`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/56196039))
- 11 bugs in the timeline flow from QML through to the wallpaper process ([`32a8de68`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/32a8de68))
- `co_await` missing on `removeTimelineAt` in `checkActiveWallpaperTimeline` — coroutine result was discarded ([`93f32d6b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/93f32d6b))
- Crash in `updateMonitorListModelData` when the timeline is inactive ([`fe75c54c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/fe75c54c))
- `setActiveTimelineIndex(-1)` triggered when removing the timeline at index 0 with 3+ sections ([`a39f6c9d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/a39f6c9d))
- `const_cast` undefined behaviour when enforcing full-day span for the basic version — section now stores `effectiveStart`/`effectiveEnd` instead of mutating const input ([`829cf949`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/829cf949))

**External process / wallpaper lifecycle**
- Orphaned detached wallpaper/widget processes now force-killed as a last resort when the cooperative quit path fails (never connected, quit undeliverable, or unresponsive) — previously they kept rendering forever with no owner. The ping-alive handler is connected once in the constructor (reconnecting per crash-restart accumulated a duplicate each time), and a process that has exited now counts as dead for crash detection ([`3c41f200`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/3c41f200))
- Godot→Godot timeline switch triggered a redundant second reload; the switch now reloads once and keeps the PCK file watcher's timestamp in sync ([`cd27cc84`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/cd27cc84))
- `ScreenPlayWidget::close()` did not stop the ping and stability timers, leaving them firing on a closed widget ([`226370f2`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/226370f2))
- Orphaned wallpaper process when live-replace placement fails ([`9cac2c91`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9cac2c91))
- UI not updated when a wallpaper crashes after exhausting its max retry budget ([`c3d6c38d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c3d6c38d))
- Saved settings (volume, fillmode) not re-applied when a wallpaper restarts after a crash ([`30958116`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/30958116))

**SDK**
- `ScreenPlaySDK` rewritten — removed `global_sdkPtr`, fixed infinite recursion, null-pointer crash, protocol mismatch, and revised the cleanup API ([`f87c6f1d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/f87c6f1d))
- `SDKConnection::readyRead` dropped messages when a ping arrived in the same TCP packet as another message ([`71b05c8a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/71b05c8a))
- `SDKConnection::close()` always returned `false` because the disconnect is async ([`721ad0cf`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/721ad0cf))
- `SDKConnection` `requestRaise` command was dead code and never fired ([`2c78f2a9`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2c78f2a9))
- Volume validation logic, double `sdkDisconnected` emission, and `global_sdkPtr` dangling on destruction ([`924e35d5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/924e35d5))
- `sendMessage` no longer blocks the GUI thread on `waitForBytesWritten` (default 30 s) when a wallpaper hangs with a full pipe; redirected log output is JSON-wrapped (`redirectedLog`) so arbitrary log text can't corrupt the frame stream or swallow ping frames ([`d1c791fb`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d1c791fb))

**Startup & UI**
- `startup()` never called when `profiles.json` had partial load failures ([`f3323f3b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/f3323f3b))
- Missing `raise()` calls so the main window reliably comes to the front ([`fa68328e`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/fa68328e))
- **`fi` ligature corruption** ("Conℓgure Content") on machines that also had a per-user Roboto install — two versions of the same family in one font database made Qt 6.11 shape with one file and rasterize with the other. The app font is now the Google Sans Flex variable font. Two latent deployment bugs surfaced and were fixed: `qtquickcontrols2.conf` was embedded under the QML module prefix but `QQuickStyle` only reads the resource root (its values never applied), and `assets/fonts` had no `install()` rule so release builds shipped no fonts at all ([`3c820f7c`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/3c820f7c))

**Misc**
- `GifWallpaper` search-type classification ([`9ca639c7`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9ca639c7))
- Sentry crashpad handler path ([`09ce97c3`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/09ce97c3))
- `brand_godot.svg` rendering in the Qt SVG renderer ([`996b4a67`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/996b4a67))
- CI: accidentally tracked `qqcoro` gitlink removed ([`dfa70327`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/dfa70327))

#### Changed
- **`LineHandle` reworked to a seconds-based model** — `endSeconds` is the source of truth (x/`timeString` derived); 15-minute snap with Shift for 1-minute steps, hover time label, and `minSectionSeconds` (300 s) enforced in `moveTimelineAt`/`addTimelineAt` and mirrored as QML drag bounds; invalid/zero-length sections rejected on profile load ([`463f70a5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/463f70a5))
- **`App` converted to a `QML_SINGLETON` `create()` factory** with `CONSTANT` read-only subsystem properties, dropping the old setter boilerplate ([`463f70a5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/463f70a5))
- **Video and Godot wallpaper settings panels normalized** — uniform compact spacing/margins, combo boxes aligned with their labels, and the wallpaper title moved out of the scrolling card into a fixed header ([`4a2156f5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4a2156f5), [`cd27cc84`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/cd27cc84))
- **Qt** updated 6.10.2 → **6.11.1**; FFmpeg Windows 8.1 → 8.1.1; `aqtinstall` pulled from git (releases lag behind Qt versions); `requires-python` bumped to ≥ 3.10 ([`f1c89742`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/f1c89742))
- **chuck_tester** switched from `FetchContent` to a **git submodule** so the framework is editable in-tree (`git submodule update --init` after cloning) ([`36cf3503`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/36cf3503))
- **vcpkg** updated to 19.04.2026 ([`64501b85`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/64501b85))

---

## [!117](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/117) Godot wallpaper engine 4.7.2

#### Fixed
- **Godot wallpapers built in release could crash on exit.** The vcpkg `godot-cpp` port never passed `GODOTCPP_TARGET`, so release builds kept `DEBUG_METHODS_ENABLED` and were mis-named as a debug library ([godot-cpp#1882](https://github.com/godotengine/godot-cpp/issues/1882)). ScreenPlay now builds against the patched port until the fix is upstream.
- **`setup.py` re-downloaded Qt on nearly every run.** It looked for the install under aqt's download-architecture id (`win64_msvc2022_64`) instead of the folder aqt actually creates (`msvc2022_64`), and also re-fetched any install older than 30 days. It now detects the real folder and validates a per-binary install marker — the requested version/module set plus the size and BLAKE2b hash of every installed DLL/exe — so a pinned Qt is only re-downloaded when the request changes or a binary is missing/truncated. Routine runs use a fast size+presence check; `setup.py --verify-qt` re-hashes every binary for a full integrity pass.
- The current vcpkg toolchain renamed zlib's runtime DLL `zlib1.dll` → `z.dll`; the sentry-native copy step in the app, wallpaper, and widget builds was updated to match.

#### Changed
- **Godot wallpaper engine updated 4.5.1 → 4.7.2** — editor, export templates, and the packed wallpaper runtime all move to Godot 4.7.2-stable.
- **godot-cpp bindings updated 4.4 → 4.5**; the GDExtension `compatibility_minimum` is now 4.5.
- **vcpkg** switched to the [`kelteseth/screenplay-vcpkg`](https://gitlab.com/kelteseth/screenplay-vcpkg) fork (current upstream master plus the godot-cpp `GODOTCPP_TARGET` fix and the custom `64-osx-universal` triplet).

---

## [!118](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/118) Audio & system-stat widgets, widget edit mode, and content editing
#### New

**Audio**
- New `AudioVisualizer` QML type, shipped as part of the **`ScreenPlaySysInfo`** module (`import ScreenPlaySysInfo`), that captures the system audio output and exposes a smoothed spectrum for widgets and wallpapers: `bands`, `bass`/`mid`/`treble`/`level`/`peak`, plus a `beat()` signal. Capture, FFT, log-spaced banding and attack/decay smoothing run in C++; QML only binds the results. Smoothing, the bass average and the beat cooldown scale with the real frame time, so a Godot scene at 144 Hz reacts like a QML widget at 60 Hz. On platforms without a loopback backend the type stays silent (`available` is false).
- Loopback capture backends: **WASAPI** on Windows, a **Core Audio process tap** on macOS 14.2 or newer, and **PipeWire** on Linux (needs `libpipewire-0.3`, otherwise the module builds silent). The macOS tap needs no screen recording permission and shows no recording indicator; macOS asks once for audio recording access when the first visualizer starts. All three follow the default output device, so switching to headphones keeps the visualizer running; on Windows that includes switching to a device that was already connected, which does not invalidate the open loopback stream. If capture cannot start or drops out (no output device yet, PipeWire restarted, missing macOS permission, a device switch whose reopen failed), it is retried in the background, every second at first and backing off to every 30 s, and `available` follows whether capture is actually running. When playback stops the bands fall to zero instead of freezing on the last sound, since WASAPI delivers no packets at all during silence.
- The capture backends, the FFT, the spectrum analysis and the system-counter readers all live in one **Qt-free library**, `ScreenPlaySysInfoNativeLib`, that the QML module links — the same split as `ScreenPlayCoreIpcLib`. Plain C++ and OS APIs only, so the Godot GDExtension — which cannot link Qt — uses the identical code instead of a second implementation. Diagnostics go through a log-handler hook each host installs (Qt forwards it into `QLoggingCategory`).
- **Godot wallpapers get the same audio and system info as QML.** Two new GDExtension classes, `ScreenPlayAudioVisualizer` (`bands`, `level`/`peak`/`bass`/`mid`/`treble`, `gain`, `smoothing`, `band_count`, plus a `beat` signal) and `ScreenPlaySystemInfo` (memory, swap, battery, uptime, with a `changed` signal). Both are thin wrappers over the shared Qt-free libraries, so a Godot wallpaper and a QML widget compute identical values from one implementation. Note the GDExtension itself still only builds on Windows. Opening a scene in the Godot editor never starts audio capture, even when it was saved with `running = true`.
- `widget_audio_bars` example: rounded bars that move with the system audio and rest in a low idle line when nothing plays.
- `widget_audio_shader` example: a glowing ring drawn by a GPU shader that reacts to the system audio.

**Tooling**
- **`--isolated-appdata` runs no longer meet a ScreenPlay that is already open.** The manager and its wallpapers and widgets used the fixed socket name `ScreenPlayIPC`, and Windows lets several pipe servers share a name, so a test run's widgets could connect to the user's own ScreenPlay and never receive their settings. An isolated run now uses its own socket name and its own accounts scope, passed to every process it starts through `SCREENPLAY_IPC_NAME` and `SCREENPLAY_ACCOUNTS_SCOPE`. The name lives in one place, `ScreenPlay::ipcServerName()` in the Qt-free `ScreenPlayCoreIpcLib`, which the Godot extension uses as well.
- `check_format_qml.py --check` no longer rewrites your working tree. It formats each file in place to compare hashes (qmlformat has no check mode), but now always restores the original afterwards, preserving mtime so incremental builds stay valid. A failed or interrupted run no longer leaves `.qml.backup` files behind, and a missing `qmlformat` reports which Qt version is expected instead of a multiprocessing traceback. Format mode also works again on macOS/Linux, where a stray `shell=True` had been running `qmlformat` with no arguments.
- **Widgets run on their own for testing and debugging.** `SPWidget --standalone` runs without the ScreenPlay app (no IPC connection, no `--mainapppid`), and `--settings <json>` applies settings as if ScreenPlay sent them. Started without arguments, from the IDE, it is standalone too and no longer attaches to a running ScreenPlay. `uv run Tools/run_widget.py <folder> --set key=value --tester-port <port>` runs a widget from `Content/` that way, and the UI tests' `standalone_widget()` helper does the same with a test account scope (`test_widget_world_clock.py` starts in under a second). `HomeAssistant` logs every message to and from the server under `screenplay.integrations.homeassistant.traffic` (debug, off by default; the login is never logged).
- **Edited widgets reach the app even while ScreenPlay runs.** `Content/` used to be copied into the build only after `ScreenPlayApp` linked, which fails while the app is open and locks its exe, so the app kept running the old widgets. A `ScreenPlayContent` target now does the copy on its own, and only when a file in `Content/` changed.
- **Unit tests are no longer part of the default build.** Most of them link `ScreenPlayLib`, so every change to the app relinked all of them. Build one by name (`tst_timeline`) or all with `screenplay_tests`. ([`5335f6ad`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/5335f6ad))
- **UI tests can drive widget and wallpaper windows.** When the manager runs under chuck (`--tester-port`), it starts every widget and Qt wallpaper process with a tester server of its own on a free port (`--tester-port` on `SPWidget` and `SPWallpaper`). `ScreenPlayManager.widgetTesterPort(folderName)` and `wallpaperTesterPort(monitorIndex)` return the port, and `helpers.child_client()` connects to it. The edit chrome, the host plate and the wallpaper root and loader have `objectName`s. New suites: `test_widget_chrome.py`, `test_widget_theme.py`, `test_wallpaper_tester.py`, `test_widget_world_clock.py`. The UI tests also find the app on macOS (`ScreenPlay.app`). Godot wallpapers have no tester, as they cannot link Qt.
- **chuck_tester fixes** for that: the tester no longer crashes on a window created in C++ (`QQuickView`, no QML context), `wait` matches values such as colours the way `get` reports them, and the Python client accepts screenshots larger than 1 MiB (a full-screen wallpaper). The flaky widget start in the UI tests is fixed by hovering the grid item before every Start attempt.
- **UI tests can profile, inspect and live-preview the app.** chuck_tester now reports the QML file and line of every item and can tell which item is drawn at a point. It can also record a QML profiler trace of a single test scenario and summarise where the time went, and run the app under Qt's live preview so QML edits show up without a rebuild. The manager accepts Qt's `-qmljsdebugger` argument for this (loopback only), so no special debug build is needed.
- **UI tests can record a video of the run.** With `SCREENPLAY_RECORD_DIR` set, `helpers.record_window()` saves the window as an mp4 while the test runs. New suites `test_timeline_day.py` (a whole day planned on the timeline) and `test_workshop_browse.py` (scroll and search the Workshop) use it.
- `Tools/build.py` builds **dev presets** incrementally: it configures only when the build dir has no cache yet and never cleans, installs or zips — that stays the deploy presets' path, which CI uses unchanged. `--target <t>...` builds just the named targets, and `--log [path]` tees the cmake output to `<build dir>/build.log` and prints a deduplicated, errors-first summary (also written to `build_diagnostics.md`) from the new `Tools/build_output_parser.py`, which understands MSVC, clang, GCC, linker, moc, qmlcachegen, CMake and ninja output. The Qt bin directory is now put on `PATH` correctly; it was appended as `bin/bin`. The build folder is read from the preset's `binaryDir` (following `include` and `inherits`), since only the release presets set `CMAKE_BINARY_DIR`.
- `Tools/setup.py --no-debug-symbols` skips Qt's debug symbols and sources (several GB unpacked); every CI job passes it. A failed or interrupted Qt download is now removed instead of being reused by the next run, a failing `aqt` call stops setup at once instead of carrying on, and an existing install that already covers the requested modules is no longer downloaded again just because the request changed.
- The agent guides are now `AGENTS.md` (was `CLAUDE.md`), and `.claude/` is tracked so the project skills are shared; per-user `settings.local.json` stays ignored. New skills: `cpp-style` (the C++23/Qt 6 conventions as the code actually is), `gitlab-review-mr` (local pre-merge review that never posts to GitLab) and `build-and-test` (building via `build.py --log`, unit tests, runtime logs, chuck UI tests, and the rule that every new user-facing feature ships with a chuck test).

**System info**
- `ScreenPlaySysInfo` gains a `Battery` type (charge %, charging state, AC line, estimated time remaining) and per-logical-core CPU load via `CPU.perCoreUsage` (PDH on Windows).
- **`ScreenPlaySysInfo` now builds and runs on macOS and Linux**, where it was previously a Windows-only module that was not even added to the build. `RAM`, `Battery` and `Uptime` read real values on all three platforms through a per-OS backend (`GlobalMemoryStatusEx`/`GetSystemPowerStatus` on Windows, Mach + IOKit on macOS, `/proc` + `/sys` on Linux). On Linux, `Battery` ignores the batteries of wireless mice and game controllers (power supply scope `Device`), reads the remaining time from either the current/charge or the power/energy pair, and reports it only while discharging, like the other platforms. `GPU`, `Storage`, `IPAddress` and `SysInfo` work everywhere via infoware and Qt.
- **`CPU` and `NetworkInterface` now work on all three platforms too**, so `widget_system_stats`, `widget_cpu_cores` and `widget_network_speed` show real values everywhere. CPU load and per-core load come from PDH + `GetSystemTimes` on Windows, `host_processor_info` on macOS and `/proc/stat` on Linux; the network byte counters from `GetIfEntry2`, `NET_RT_IFLIST2` and `/sys/class/net` respectively. `NetworkInterface` monitors the first wired adapter, else Wi-Fi, skipping VPN/virtual adapters and Linux bridges (`docker0`, `virbr0`, `br-*`); if none is up when it starts, it picks one as soon as one appears.
- The CPU name, core/thread counts, clock and cache sizes no longer go through **WMI**: Windows reads them from the registry and `GetLogicalProcessorInformation` instead, which drops the `Qt6::AxContainer` dependency and roughly 200 lines of COM/`QAxObject` code. `CPU.socketDesignation` was the only value WMI uniquely provided and is now always empty. `CPU.l2CacheSize` and `CPU.l3CacheSize` changed meaning: they were the total in KB and are now the size of one cache in bytes, the same on every platform.
- Network speed no longer spikes when a byte counter wraps or an interface resets — that sample is skipped instead. macOS counters are truncated to 32 bits by the kernel and wrap every 4 GB, which previously produced an absurd reading.
- Every `#ifdef Q_OS_*` is gone from `ScreenPlaySysInfo`; platform code lives only in the per-OS backend files.
- The Linux build is wired up end to end: `infoware` (needed by `GPU`/`SysInfo` on every platform) is installed by `Tools/setup.py`, and the PipeWire capture backend — which compiles into the Qt-free `ScreenPlaySysInfoNativeLib` — no longer reaches for the Qt-only `Q_UNUSED` macro, so the module builds under GCC.
- `widget_cpu_cores`, `widget_network_speed` and `widget_battery` example widgets.
- **GPU load and video memory** on every platform. `GPU` gains `usage` (the busiest adapter, in percent), `hasUsage` and `gpus`, one entry per adapter with its `name`, `usage` and `memoryUsed`/`memoryTotal`, polled every `tickRate` ms. The new Qt-free `GpuLoadReader` (`gpumetrics.h`) uses the vendor-neutral OS sources the system monitors use: the `GPU Engine` PDH counters plus DXGI on Windows, IOKit `PerformanceStatistics` on macOS, and on Linux the `amdgpu` sysfs files and NVML, loaded at runtime so the build needs no NVIDIA SDK. Intel GPUs on Linux report no load (`hasUsage` is false), since i915/xe publish engine time only to privileged readers. `ScreenPlaySysInfoNativeLib` now links `dxgi` on Windows and `${CMAKE_DL_LIBS}` on Linux.
- `widget_gpu_usage` example widget: the GPU load of the last minute as a bar chart, video memory, and one row per adapter when there are several.
- **`NowPlaying`**: the track the system is playing (`title`, `artist`, `album`, `player`, `playing`, `position`/`duration`, `artUrl`) plus `playPause()`, `next()` and `previous()`. Windows reads the Global System Media Transport Controls session, so every player that shows up in the Windows media flyout works; Linux reads any MPRIS player over D-Bus, preferring one that is playing. macOS asks Music and Spotify over Apple Events, since the system-wide now-playing API answers only apps signed by Apple since macOS 15.4; macOS asks once for permission to control them (new `NSAppleEventsUsageDescription` in `Info.plist`), and a player that is not running is never launched. Cover art is a URL from the player where it gives one, otherwise the image is written to a temporary file.
- **`WiFi`**: the network name, signal strength in percent and dBm, and adapter name of the first wireless adapter, via the WLAN API on Windows, CoreWLAN on macOS and NetworkManager on Linux (falling back to `/proc/net/wireless`, which has no network name). Windows 11 24H2 and macOS reveal the network name only to apps with location access; without it `ssidRestricted` is true and only the signal is shown.
- Both run their OS calls on a worker thread, so a player that hangs on IPC never blocks the widget. Unlike the counters above they live in the Qt module with one backend file per OS (`nowplaying_{win,linux}.cpp`, `nowplaying_mac.mm`, `wifi_*`), not in the Qt-free `ScreenPlaySysInfoNativeLib`: the Godot wallpaper has no use for them and Linux talks D-Bus through QtDBus. `ScreenPlaySysInfo` now links `Qt6::Concurrent`, plus `windowsapp`/`wlanapi` on Windows, AppKit/CoreWLAN on macOS and `Qt6::DBus` on Linux.
- **`Storage` lists only real drives.** Pseudo and system volumes (tmpfs, squashfs, overlay, snaps, `/boot`, the macOS `/System/Volumes/*` snapshots) are left out, and `refresh()` updates the rows in place while the drives stay the same instead of resetting the model, so bound delegates keep their state.
- `widget_disk_usage`, `widget_calendar`, `widget_sun_moon`, `widget_now_playing`, `widget_wifi`, `widget_twitch_live`, `widget_twitch_alert` and `widget_home_assistant` example widgets. Twitch Alert shows a card with a ripple and a chime when a channel on your list goes live (or, if you turn it on, any channel you follow), since Twitch does not let apps read its notification bell settings. Sun & Moon geocodes the city once through `Weather`, then computes sunrise, solar noon, sunset, day length (including polar day and night) and the moon phase locally. The calendar numbers weeks by ISO 8601 and follows the locale's first weekday. Home Assistant shows and switches the entities on your list: lights, switches, fans, covers, locks and media players get a toggle, scenes, scripts and buttons a run button, sensors show their value.
- Every example widget added in this MR now has its own `ContentTypes::ExampleContent` value (`WidgetAudioBars` … `WidgetGpuUsage`) instead of falling back to `ExampleOther`, so tests can address it. `test_example_widgets.py` starts all 23 example widgets and checks inside each widget's own process that its QML loaded, saves a screenshot of each, and fails on a QML error or a missing image in its log. A second test adds a channel to Twitch Alert through its settings, fires `wentLive` and checks that the alert card shows, its sound loads, and the card goes away again on dismiss and on `wentOffline`.

**Integrations**
- **New `ScreenPlayIntegrations` QML module** (`import ScreenPlayIntegrations`) for the online services widgets talk to, next to `ScreenPlaySysInfo`, which now only covers the local machine. It holds `Weather` (see Changed), `Twitch` and `HomeAssistant`.
- **`Twitch`**: which Twitch channels are live (`liveStreams`: name, game, title, viewer count and a thumbnail URL), for the channels named in `channels` plus, with `includeFollowed`, every channel the account follows. It asks the Helix API once a minute (`tickRate`) and fires `wentLive`/`wentOffline` on changes. Channels that are already live when the widget starts, or when they are added to `channels`, do not fire `wentLive`. It uses the Twitch account from `accountId` (see Accounts) and refreshes its token on expiry; Twitch refresh tokens are single use, so a widget process first takes a token another process already refreshed instead of spending its stale one and logging everyone out.
- **`HomeAssistant`**: live entity states from a Home Assistant server over its WebSocket API, using the server from `accountId` (see Accounts). Set `entities` to the entity ids to watch and read `states` (name, state, unit, device class, attributes, last changed) in that order; `availableEntities` lists every area and entity on the server for a picker. An area is listed as `area.<area_id>`: it is on while any of its lights is on, and `toggle()` turns them all off, or on if none is, like the light toggle on a Home Assistant area card. An area without lights switches its switches, fans and input booleans instead. A plug in a room with lights is left alone, so switching off the lights never cuts its power, and a plug that refuses to turn off can no longer keep the area stuck on. Entities belong to the area set on them or else to their device's area (read from the area, device and entity registries); hidden and config/diagnostic entities are left out. Updates arrive through `subscribe_entities`, limited to the watched entities, and fire `entityStateChanged`. `toggle()` picks the right service per domain (`scene`/`script` turn on, `button` presses, `lock` locks or unlocks, the rest `homeassistant.toggle`); `callService()` calls any other. `setOn()` turns an entity or area on or off outright, which the widget's switch uses: a light group can switch its bulbs yet keep reporting the old state, and a toggle would then send the wrong command. A device can take up to a minute to answer, so an entity or area stays in `busyEntities` until its call is answered; the widget's switch shows the user's choice and "…" meanwhile and still sends further presses, like the Home Assistant web UI. A call that succeeds clears an earlier error. It reconnects with backoff after a dropped connection, and a missed ping reply (the PC woke from sleep) forces a reconnect.
- `tst_homeassistant` runs `HomeAssistant` and `HomeAssistantAccountLogin` against a fake WebSocket server: adding a server (and a rejected token), states, compressed state diffs, areas, service calls, two servers that need a choice, and removing the account. It uses its own accounts scope, so the real accounts are untouched.
- **`BambuLab`** and a **Bambu Lab Printer widget**: the print job of a Bambu Lab 3D printer (progress, layer, time left), its nozzle, bed and chamber temperatures and the filament loaded in the AMS. The job is drawn as a boat that builds up layer by layer in the active filament's color, with the toolhead moving on the printer's frame. It talks to the printer directly over the local network, so no Bambu account or cloud is needed, and it only reads the printer's status. `tst_bambulab` runs it against a fake printer.
- **`FritzBox`** and two widgets for a **FRITZ!Box** router. **FRITZ!Box Internet** shows download and upload right now with a graph of the last 100 seconds, how much of the line that is, the external IP address, how many devices are online (and how many over Wi-Fi) and how long the connection has been up. **FRITZ!Box Calls** shows an incoming call while it rings, with the caller's name from the box's phone book, the call being made and how long it has been going, and as many of the latest calls as fit its height, with missed ones in red. It can be made as small as one call. Everything comes from the box itself over TR-064 on the local network, plus its call monitor (port 1012) for live calls; the widgets only read. The box counts traffic only for the whole line, not per device. `Tr064Client` does the SOAP calls and the HTTP digest login itself, since Qt's own login hangs instead of failing when the box refuses a password. `test_fritzbox.py` adds a box and runs both widgets against a fake FRITZ!Box that answers like a FRITZ!Box 7590: a refused password, the data rates, a box that goes away, and calls that ring, connect and hang up.
- **FRITZ!Box Phone widget: this computer as a phone of the FRITZ!Box.** It rings for incoming calls with the caller's name from the box's phone book, calls out from a keypad that suggests phone book contacts, and calls back anyone from the box's call list with a click. During a call it shows the time, a halo that moves with the other side's voice, mute, and a keypad that sends tones (for menus of answering machines and hotlines). The computer registers at the box as one of its IP phones over SIP and talks in HD voice (G.722, 16 kHz) wherever the box offers it, otherwise in G.711, so it rings and calls out like any other phone on the box; closing the widget takes it off the box again. `SipPhone` is the QML side; `SipEngine` runs the SIP and RTP work in [libre](https://github.com/baresip/re) on its own thread and talks to the Qt side through queued calls and signals only. The microphone and speaker run at whatever format the device prefers and are converted to and from 16 kHz in `PhoneAudioStream` with speexdsp's resampler, with a short jitter buffer for the speaker. The G.722 codec is ScreenPlay's own (`G722::Encoder`, `G722::Decoder`); `tst_phoneaudio` checks it bit for bit against FFmpeg's and checks that the resampler keeps the voice and filters out what would alias. `FritzBox` now also offers its phone book (`contacts`, `contactName()`). On Windows, ScreenPlay has to be allowed through the firewall when Windows asks, or the box cannot ring it. `test_fritzbox_phone.py` sets the phone up and runs the widget against a fake FRITZ!Box that speaks SIP like a 7590: an incoming call that is answered, carries HD audio both ways and is hung up, a declined call, an outgoing call with ringing, A-law audio, mute, keypad tones and hang-up, a busy line, and a refused phone password.
- **Settings ▸ Phone** picks the microphone and speaker of the phone widget, from every device or the system's default. "Test microphone" shows a live level, "Play a sound" plays a chime on the speaker, and "Hear yourself" records three seconds and plays them back. A running widget switches devices as soon as another one is picked, even during a call. `PhoneAudio` (a QML singleton in `ScreenPlayIntegrations`) keeps the choice in `ScreenPlay/Phone.ini`, shared by the app and the widget processes like the accounts. `test_fritzbox_phone.py` runs all three tests and picks another device.

**Accounts**
- **Settings ▸ Accounts** lists the Twitch accounts and Home Assistant servers widgets can use. "Add Twitch account" runs the OAuth device code flow (confirm a short code on twitch.tv, so no client secret ships); "Add Home Assistant server" takes the address and a long-lived access token and only saves them after the server accepted them, named after the server's own name. Logging in again with the same account updates it. Remove asks first and, for Twitch, revokes the token. Logins happen only here, never in a widget.
- **Widgets pick their account with a new `account` setting type** (`"type": "account", "service": "twitch"` in `project.json`). With exactly one account of that service the widget uses it and there is nothing to pick; with several, the widget's settings on the Configure page show a dropdown; with none, a button leads to Settings ▸ Accounts. A removed account is never replaced on its own when several are left. Twitch Live, Twitch Alert and Home Assistant use it and show a short note instead of a login form when they have no account.
- **Tokens are kept in the system's password store** (Windows Credential Manager, macOS Keychain, libsecret on Linux) through QtKeychain; the account list itself is `ScreenPlay/Accounts.ini`. `AccountStore` (a QML singleton in `ScreenPlayIntegrations`) holds both and is shared by the app and every widget process, which pick up added or removed accounts within a few seconds. `TwitchAccountLogin` and `HomeAssistantAccountLogin` add accounts. `test_accounts.py` adds and removes a server through the dialog against a fake Home Assistant, and checks that a running widget connects to the only server and falls back to its note once it is removed.
- **Bambu Lab printers can be added in Settings ▸ Accounts.** Printers on your network show up on their own; otherwise enter the printer's IP address and serial number. The access code is on the printer's screen, in its network settings.
- **A FRITZ!Box can be added in Settings ▸ Accounts** with its address, a FRITZ!Box user and its password. The dialog explains step by step how to create that user, and the Home Assistant dialog how to get an access token.
- **One "Add account" button with a menu** replaces the row of buttons, one per service, in Settings ▸ Accounts.
- **A FRITZ!Box account can make this computer one of the box's IP phones.** "Phone" on the account lists the IP phones set up on the box (read over TR-064, `X_AVM-DE_GetClients`); pick one and enter its password. The dialog explains how to create an IP phone in the FRITZ!Box, and a FRITZ!Box user that may not list the phones types the phone's user name in. The account row shows the phone, and logging in to the box again keeps it. `FritzBoxAccountLogin` gained `loadPhones()`, `setPhone()` and `removePhone()`, and `AccountStore` `setDetails()`.

**Widgets & edit mode**
- **Widgets and wallpapers use the app's look.** Both processes now apply the dark Material theme and the orange accent, so controls inside widget and wallpaper content match the main app instead of Qt's defaults. They keep the system font: on Windows the app's bundled fonts cost about 110 MB per process ([QTBUG-140447](https://bugreports.qt.io/browse/QTBUG-140447)), and every widget and wallpaper runs in its own process.
- **Edit mode for widgets.** "Move widgets" in the tray menu puts every running widget into an edit mode; only then does a widget show a drag bar with a close button and a resize grip in its corner. Outside edit mode a widget is pure content — nothing is drawn over it and nothing swallows its clicks. Previously an invisible 20 px strip across the top of every widget was always live, so the top of an interactive widget could never be clicked, and there was no hint the strip existed. The close button turns red on hover. Widgets started while edit mode is on come up with their chrome already visible. The chrome is overlaid rather than added to the window, so toggling edit mode never moves or resizes a widget.
- **Widgets can be resized.** Dragging the corner grip in edit mode resizes the widget; the minimum size is clamped so a widget can never be shrunk into something that cannot be grabbed again. The size is not persisted and resets when ScreenPlay restarts.
- **Bundled widgets scale with their window.** Every example widget now derives a `scaleFactor` from its current size against the size it was designed for, and multiplies its fonts, margins, spacings, radii and drawn geometry by it — so making a widget bigger makes its content bigger instead of adding empty space.
- **Edit mode is now a first-class control, not just a tray entry.** A dedicated toggle in the quick-action toolbar row (and the tray) expands to a "Finish" label while active. Adding a widget drops straight into edit mode so it can be placed right away, and leaving edit mode writes the widget positions to `profiles.json` immediately instead of on a debounce, so a hard shutdown can no longer lose the last move. The running widget's drag bar points back to the main app to finish. ([`2289e9ab`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2289e9ab))
- **Widget corner radius setting.** Settings ▸ Wallpaper and Widgets has a "Widget corner radius" slider (0–32 px, `Settings.widgetCornerRadius`, saved as `WidgetCornerRadius`) that every running widget follows live. The manager passes it at start (`--cornerradius`) and sends each change over the SDK connection; the widget rounds its native backdrop, its edit chrome and a mask over its content to the same value. The default is 8 px, and 0 on Windows 10, whose blur cannot be rounded.
- **Widget theme setting.** Settings ▸ Wallpaper and Widgets has a "Widget theme" choice, Dark (default), Light or Follow system (`Settings.widgetTheme`, saved as `WidgetTheme`), applied live like the corner radius (`--theme` at start, then over the SDK connection). Follow system tracks the operating system's dark mode while widgets run. The widget host sets `Material.theme`, so widget content picks up `Material.foreground` and the other theme colours.
- **Widgets tab on the Configure page.** It shows every running widget on a map of your monitors, each monitor with its current wallpaper and each widget at its real position and size, plus a panel with the selected widget's size, settings and a Close button, split by a handle you drag to make the panel wider. "Edit layout" and "Close all" sit on the right of the page's tab bar, like "Remove wallpaper" on the Wallpaper tab; Close all asks first. Without widgets, "Browse widgets" opens Installed on the Widgets tab (`InstalledListFilter` now exposes its `searchType`, and the Installed tab bar opens on it). A widget declares its settings like a wallpaper, under `properties` in its `project.json` (`bool`, `slider`, `color`, `file`, plus the new `text` and `list`); a change reaches the running widget right away, is saved per widget in `profiles.json`, and is sent again whenever the widget starts. Which settings a widget has always comes from its `project.json`, with the saved values filled in, so a setting a widget gains later shows up for widgets saved before. A `list` setting is a list of entries with a field to add one; with `"suggestions": "timeZones"` it offers the system's time zones, and with `"suggestions": "homeAssistantEntities"` it searches the entities and areas on the server picked in the widget's account setting. The field is Qt's `SearchField`, with the matches in its popup. A list reaches the widget as a JSON array, which `ScreenPlaySDK` passes on as JSON text and the widget host turns back into a list. **Every example widget is set up there now, instead of in the widget or its source code.** The World Clock's cities are a list of time zones, with daylight saving time for every zone from the system's time zone data through the new `TimeZones` QML singleton in `ScreenPlayCore` (the hand-written EU/US rules are gone). Twitch Live and Twitch Alert take their channels and the follow and sound switches, Weather and Sun & Moon their city, Home Assistant its entities, The Guardian its section and Disk Usage whether to hide read-only drives. The widgets' own editors and their `.ini` files are gone. The Digital Clock has seconds, date and a 12-hour clock. New `ScreenPlayManager` API: `runningWidgets`, `closeWidget(appID)`, `projectSettingsForWidget(appID)` and `setWidgetValue(appID, key, value, category)`; the widget process now reports its size along with its position. `test_configure_page.py` covers both tabs, a setting reaching the widget process and `profiles.json`, settings surviving a restart, and adding and removing World Clock time zones and setting the Weather city through the page; `test_accounts.py` finds a Home Assistant area through the page's search.
- **New widgets no longer all start in the top-left corner.** A widget started from Installed takes the first free spot in a grid along the right edge of the main screen, top to bottom and then column by column, skipping the space the running widgets take up (`ScreenPlayManager::nextWidgetPosition()`).

**Content editing**
- **Edit installed content in place.** A new "Edit…" entry in the installed content menu (for your own content; shipped examples and Workshop items are not editable) opens a popup to change an item's title, description and tags, and to capture a fresh preview image straight from running QML content — with a frame-scrub slider for video wallpapers. The installed grid refreshes its thumbnail as soon as a preview changes (a `previewRevision` token busts the image cache), and previews are overwritten in place so the file watcher keeps firing. A captured preview is only written when you press Save. A picked image is re-encoded, so a JPEG really becomes `preview.png`, and a file that cannot be decoded is rejected without touching the existing preview. ([`05c4dc7b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/05c4dc7b))

**Wallpapers**
- **Fjord Cave Godot wallpaper**: a warm campfire in a cave high above a fjord at sunset, with snow blowing past the entrance, an aurora and a crackling fire. Fog, sun, sky, aurora, water, fire, snow and the fire sound can be changed in the wallpaper settings.
- **Godot wallpapers get their own settings**: the settings in a Godot wallpaper's `project.json` now reach the running scene, which applies them in a `set_wallpaper_property(key, value)` function. They are applied again when the scene reloads.

#### Fixed

**Wallpapers**
- **Video wallpapers no longer fast forward after the PC wakes from sleep** on Windows. Qt's FFmpeg player kept its clock running during sleep and then raced through the video to catch up. The wallpaper now notices the resume and resyncs the video at its current position.

**System info**
- **`NetworkInterface` started with a huge speed spike.** Its first sample was timed against a timestamp taken a millisecond earlier, so the bytes counted since boot were reported as the speed of that millisecond. The first sample now only primes the counters.
- **`Uptime` reported overlapping units.** `hours`, `days` and `years` were running totals rather than the remainder within the next larger unit, so a machine up for one day and two hours reported `DAYS 1` next to `HOURS 26`. `widget_system_stats` prints them together, so it read as nonsense. Each value is now the remainder within its parent unit.
- **`Storage` reported `isReadOnly` as `isReady`**, so every mounted drive looked read-only, and announced one row too many when it loaded.
- **`GPU` named the last adapter it found**, so with an integrated and a discrete GPU the name could be the integrated one. It now names the adapter with the most video memory.

**Widgets**
- **Widgets on macOS sat at the normal window level.** Only `FramelessWindowHint` was set, so a widget dropped behind whatever you focused, appeared in Mission Control and Cmd-Tab, and did not follow you across Spaces. Widgets now sit on the desktop like the macOS widgets: above the wallpaper and the Finder icons, so they can still be clicked, but below every app window. They follow you across Spaces, stay out of Mission Control and Cmd-Tab, and stay visible when another app takes focus.
- **Widgets on Windows came to the front when clicked** and then covered your app windows. They now always stay below every app window, like on macOS.
- **Widgets had no window setup at all on Linux** — the platform branch only covered Windows and macOS, so a widget was a normal decorated window with a title bar underneath its own chrome. It is now a frameless utility window that stays out of the taskbar and window switcher.
- `widget_year_countdown` never declared an `implicitHeight`, so it was laid out at the 100 px fallback height instead of its intended size.
- **Analog clock had no second hand and showed wrong times.** Two of its images were never shipped. Cities with a half-hour offset (Mumbai) showed the wrong hour, and daylight saving time was ignored.
- **Weather showed the wrong icons.** Fog showed a sun and rain showers showed snow.
- **Hacker News showed no point counts.** The points were never read from the feed.
- **Wallpaper and widget logs lost their last lines.** The log file was never flushed, and these processes are usually ended without running destructors, so the lines written just before a crash or close (including QML load errors) never reached the file. Every line is now flushed as it is written.
- **Widgets and wallpapers could keep running after ScreenPlay let go of them.** A widget closed while it was still loading was never shown, and the fade-out that ends the process never runs in a window that isn't shown, so the process stayed open with nothing on screen. A process that could not connect to ScreenPlay at all ignored that and kept running too. Both now quit: widgets 2 s and wallpapers 3 s after the connection ends, even if their fade-out never finishes.
- **Closing a single widget from its close button now persists.** It already closed gracefully via a `widgetClose` command, but the removal was never saved, so the widget returned on the next start. A user close now writes `profiles.json`, and quitting leaves the saved widgets untouched. ([`64926db5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/64926db5))
- **HTML widgets**: they never appeared. The widget window was never shown, and the page address was read from a property that does not exist.
- **A checkbox in the wallpaper settings saved the opposite of what it showed.** It read its state before the click had toggled it.
- **Sliders in the wallpaper and widget settings only knew whole numbers.** Their range, step and value were `int` properties, so a setting from 0 to 3 in steps of 0.05 could only be 0, 1, 2 or 3. While dragging, the label showed a value computed as if the range started at 0, so it changed when you let go. Sliders now keep decimals, show as many as the step has, and show the same value while dragging and after release. Opening the settings no longer saves values the slider passes through while it loads.
- **Widget settings sent from ScreenPlay broke on text values.** The widget host built QML source code out of each value and evaluated it, so a string was read as an identifier. Values are now assigned directly, converted to the type of the widget's property, and held until the widget has loaded.

**Installed**
- **Loading the installed list could crash the app.** The background scan appended rows to the installed model, updated its count and emitted its signals from a worker thread while the grid was reading the model on the GUI thread. The worker now only reads and parses the `project.json` files; the rows are inserted on the GUI thread in one batch once the scan finishes. `count` now counts only items that loaded successfully, not every folder that had a `project.json`.

**Content folder**
- **The Steam version could not find the Steam Workshop folder** unless ScreenPlay ran from inside a Steam library (`steamapps/common/ScreenPlay`), for example in a development build. The Installed tab then showed "Unable to access Steam Workshop folder" and the save location stayed empty. `Settings::initSteamInstalledPath()` now also looks where Steam is installed on each platform (registry and default path on Windows, `~/Library/Application Support/Steam` on macOS, native, Flatpak and Snap on Linux) and checks every library in its `libraryfolders.vdf`. It picks the library that already has the workshop folder, then the one ScreenPlay is installed in, then the main one. It still does not use the Steam API.
- **The popup shown when no content folder is found now helps fix it.** It shows where the Steam Workshop folder usually is on this platform and explains what to pick for a second Steam library. **Search again** reruns the search and **Choose folder** opens a folder picker on the spot, instead of only linking to Settings.
- **Settings ▸ Set save location** saved the folder the dialog opened in, not the one you picked. The help text under it was always empty; it now shows the Steam Workshop folder for this platform instead of two Windows example paths.

**Monitor selection**
- **Refreshing the monitor list hid the running wallpapers.** Clicking refresh, or plugging in or removing a monitor, cleared each monitor's wallpaper preview until the page was reopened. The previews now stay.

**Timeline**
- **A timeline section that failed to load left a hole in the day.** If a section could not be loaded (for example because its wallpaper folder was gone), it was skipped and the timeline saved without it, so no wallpaper ran during those hours, from then on. On start, ScreenPlay now stretches the neighbouring section to fill the gap and saves the fixed timeline.

**Create wizards**
- Wizard pages tall enough to scroll now show their scrollbar whenever they are scrollable, with a reserved gutter so it no longer overlaps the content; the oversized left preview is capped so most wizards fit without scrolling at all, and the GIF import drop area matches the image preview height. `FileSelector` and `ImageSelector` gained an implicit size so they lay out correctly inside a `Layout`. ([`9fa16fd8`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/9fa16fd8), [`05c4dc7b`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/05c4dc7b))
- Tags, the add-tag button and the tag close button are now vertically centred in the tag selector row. ([`15ab52f1`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/15ab52f1))

**Workshop**
- **Your Workshop item pages and your Steam profile faded to white** below the preview image, even in the dark theme. The fade now uses the app's theme colour.

#### Removed
- **The "Configure Content" button in the top bar**, and with it `UiAppStateSignals.setToggleWallpaperConfiguration()` / `requestToggleWallpaperConfiguration`. The Configure tab replaces it (see Changed).
- **`ContentTypes.SearchType.Scene`.** Replaced by `QML`, `HTML` and `Godot` (see the filter split under Changed); QML that filtered on `Scene` must switch to one of them.
- **Windows registry settings storage.** Settings live in `settings.ini` now (see Changed); old registry values are not read or migrated.
- **The WMI / `Qt6::AxContainer` dependency** of `ScreenPlaySysInfo`. With it, `CPU.socketDesignation` is always empty.

#### Changed

**Configure page**
- **Content settings are a page instead of a popup.** A new "Configure" tab in the navigation, next to Installed, has a Wallpaper tab (the timeline and per-monitor wallpaper settings, as before) and a Widgets tab (see New). The tray entry "Change Wallpaper settings" opens it.
- **Wallpaper settings use the full height of the page.** The timeline and monitors sit on the left and the settings on the right, split by a handle you drag to make the settings wider. All settings of a wallpaper are one scrolling list: the controls for its type (Video: volume, fill mode, FPS limit; Godot: volume, FPS, 3D scaling, 3D render scale; QML and website: FPS limit) come first, then its `project.json` settings. Godot wallpapers now show their `project.json` settings too. The rows are more compact, built from the shared `SettingRow`, `SettingSlider`, `SettingComboBox`, `SettingValue` and `SettingHeadline` components in `qml/ContentSettings`.

**Installed**
- **Installed tab wallpaper filter split by type.** The single "Scenes" category is gone; QML, HTML (and website) and Godot wallpapers each get their own `SearchType`, tab and icon (Qt, HTML5, Godot), with Videos (and GIF wallpapers) on its own tab. A divider separates wallpaper types from widget types, and each tab shows a hover tooltip and opens its documentation page on double-click.
- **Switching Installed tabs is smoother.** The old items fade out and the new ones wave in, the same way on every tab. Before, switching to All removed every item and added it back. A search now stays within the selected tab. ([`8716a1b2`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/8716a1b2), [`c8bd1943`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/c8bd1943))

**Widgets**
- **The widget backdrop no longer uses the undocumented Windows accent-policy blur where a supported API exists.** On Windows 11 22H2 and newer the widget uses the DWM system backdrop with rounded corners; the old `SetWindowCompositionAttribute` blur — which smears while a window is dragged — remains only as the Windows 10 fallback. `Qt::BypassWindowManagerHint` was dropped, as it disables DWM composition effects and per-monitor DPI handling. macOS gains an equivalent backdrop through an `NSVisualEffectView` in a child window, rounded to match.
- **"Close all" treats widgets like wallpapers.** Both the toolbar button and the widget section in the content settings now also remove the closed widgets from the saved profile, so they no longer come back on the next start.
- **Widget window setup is now one implementation per OS**, selected at build time (`widgetintegration_{win,mac,linux}.cpp`), mirroring the split `ScreenPlayWallpaper` already uses. `widgetwindow.cpp` no longer branches on the platform at all — the `QSysInfo::productType()` string comparisons and the inline `#ifdef Q_OS_WIN` blur code are gone.
- **Widget content is clipped to the window's rounded corners.** It used to be drawn square over the rounded backdrop. On Windows 11 the acrylic blur is kept for 0, 4 and 8 px, the only corner shapes DWM can draw; any other radius shows the widget without blur instead of square blur corners. `WidgetIntegration::cornerRadius()` is gone; `setBackdropEnabled()` takes the radius.
- **One background for every widget.** The widget host draws it (`#12151c` dark, `#f4f5f7` light), rounded and clipped to the corner setting. Nine bundled widgets that painted their own full-size panel no longer do, and every bundled widget takes its text and track colours from the Material theme instead of hard-coded white, so all of them work in both themes; `widget_system_stats` no longer forces the dark theme.
- **Example widgets redesigned.** All bundled widgets share one compact look: the same spacing, type sizes and theme colours, and small designed states for loading, errors and "nothing here". The oversized ones shrank a lot (system stats was 1200×600, weather 900×650, the audio shader 800×800).
  - **System stats** is now a small dashboard: CPU, memory, GPU, uptime, the main disks and your local and public IP, instead of a long list of every network address.
  - **Weather** shows today with the condition in words plus the next six days. Click the city name to change it; it is remembered. It no longer starts on a fixed city.
  - **Analog clock** is now a world clock with clean drawn faces, daylight saving time for the US and EU cities, a dark face at night, and "Tomorrow +9h" under each city. It opens on the city closest to you and pages with arrows.
  - **Hacker News** has small Top / Best / New / Jobs tabs and shows points, comments and "3h ago". **The Guardian** list is compact and shows the section and age of each story.
  - **xkcd** fits its size to the comic, shows the title and number, and has previous / random / next buttons.
- **`ScreenPlayWeather` is now `Weather` in `ScreenPlayIntegrations`.** Widgets that used it change `import ScreenPlayWeather` to `import ScreenPlayIntegrations` and the type `ScreenPlayWeather` to `Weather`; the icons moved to `qrc:/qt/qml/ScreenPlayIntegrations/assets/icons/`. The CMake targets are `ScreenPlayIntegrationsLib` / `ScreenPlayIntegrationsLibplugin`, and `tst_ScreenPlayWeather` is now `tst_ScreenPlayIntegrations`.

**ScreenPlay Pro**
- **New look for the Pro button and window**: the button in the top bar is now a rounded pill that opens the Pro window for everyone, and Pro and Ultra owners see a thank-you there instead of the offer. The window lists what Pro unlocks as cards, and its "Get ScreenPlay Pro" button now opens screen-play.app instead of only closing the window.

**Quitting**
- **Quitting shows a closing screen.** While the running wallpapers and widgets close, the window shows "Closing ScreenPlay" with a progress bar instead of briefly showing the empty widget and wallpaper pages. `App.isExiting` tells QML that the shutdown has started.

**Settings page**
- **The settings page has a sidebar.** It lists every section and its settings; a click scrolls there, and the entry of the part you are reading stays highlighted. The settings use the full width of the window.

**App settings**
- **App settings moved from the Windows registry to an INI file.** The `QSettings` store is now a `settings.ini` next to `profiles.json`, one location on every platform. Clean break — old registry values are not migrated. `Util::settingsFilePath()` is the single source for the path. ([`7f1618c5`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/7f1618c5))

**Dependencies**
- **QtKeychain 0.17.0** for the account tokens, fetched with `FetchContent` and built against the Qt from aqt (the vcpkg port would pull in its own `qtbase` and `qttools`). Linux needs `libsecret` (`libsecret-1-dev`, `libsecret-devel`, `libsecret`), which `setup_linux.sh` now installs and the CI images therefore carry.
- **Qt 6.12.0** (was 6.11.1), with **Qt WebEngine 6.140.0**. Since 6.12, WebEngine is versioned separately. aqt master still installs a stale pre-release WebEngine for 6.12 that crashes the wallpaper process on start (missing `QAccessibleInterface` entry point), so `pyproject.toml` pins aqt to the head of [aqtinstall#1048](https://github.com/miurahr/aqtinstall/pull/1048) and `setup.py` requests `qtwebengine@6.140.0`. Return to aqt master once that PR is merged.
- **paho-mqtt** (Eclipse Paho C, from vcpkg) for the local connection to Bambu Lab printers.
- **libre 4.10.0** (`baresip-libre` from vcpkg, BSD-3-Clause) for the phone widget's SIP and RTP, **speexdsp 1.2.1** (vcpkg, BSD-3-Clause) for its resampling, and **Qt Multimedia** in `ScreenPlayIntegrations` for its microphone and speaker. The new vcpkg packages rebuild the Linux CI images.
- **ccache** is used automatically when it is installed (`SCREENPLAY_CCACHE`, on by default). On MSVC and clang-cl, Debug and RelWithDebInfo builds now embed debug info in the objects (`/Z7`) instead of a shared PDB (`/Zi`), which ccache can't cache. The linker still writes the final `.pdb`.
- **clang-format 22** (was 21) in the CI `formatting` job. Clang 22 writes empty braces as `{ }`, so the C++ sources were reformatted once to match; run the format check with clang-format 22 locally.
- **Linux CI uses prebuilt Ubuntu 26.04, Fedora 44 and Arch images** with everything the setup scripts install baked in (distro packages, vcpkg packages, Qt, Godot, FFmpeg, ECM and layer-shell-qt), instead of installing and building them in every job. A change to `Tools/defines.py` or the setup scripts rebuilds the images. The `linux_ci_images` job builds them from `Tools/docker/` in every pipeline on a protected branch or tag and pushes them to the project's container registry, so gitlab.com runners can use them too. The new Arch job is a build check only, and `setup_linux.sh` now also installs the packages on Arch and CachyOS.
- **Setup scripts for Windows and macOS**: `Tools/setup_windows.ps1` (winget) and `Tools/setup_mac.sh` (Homebrew) install the build tools before `setup.py`, like `setup_linux.sh` does on Linux.
- **Visual Studio 2019 is no longer supported.** `build.py` finds Visual Studio 2022 or 2026 Community.
- **The Godot wallpaper build no longer writes into the source tree.** `build_godot.py` copies the Godot project to `<build dir>/GodotProject` (`--project_path`) and exports from there, together with the `ScreenPlayGodotWallpaper` library from this build. Before, the extension was built into `ScreenPlayWallpaper/Godot/ScreenPlayGodot/ScreenPlayGodotWallpaper/lib/`, and every DLL in that folder was copied into the build. That included old dependency DLLs left over from earlier builds, so an outdated OpenSSL replaced the current one and the app failed to start with `0xC0000139` (entry point not found). Deleting the build folder now removes all Godot output. Delete an old `lib/` folder there by hand.
- **chuck_tester** updated to 0.2: hover, scroll, window, set and invoke commands, and a version handshake between client and server. It also finds items a control parents to itself instead of to its `contentItem`, such as the handles of a `SplitView`.
- **vcpkg** rebased onto current microsoft/vcpkg master (2026-09-24). The `screenplay-vcpkg` fork still carries the patched godot-cpp 4.5 port, as upstream is on 4.4 without the `GODOTCPP_TARGET` fix ([godot-cpp#1882](https://github.com/godotengine/godot-cpp/issues/1882)).
