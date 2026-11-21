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

**Widgets**
- **Audio visualizer**: widgets and wallpapers can react to the sound your PC plays (`AudioVisualizer` in `ScreenPlaySysInfo`). Works on Windows, macOS 14.2+ and Linux (PipeWire).
- **System info on every platform**: CPU, per-core load, GPU load, RAM, battery, network speed, Wi-Fi and drives now work on Windows, macOS and Linux.
- **Now playing**: shows the track any media player is playing, with play/pause and skip.
- **FRITZ!Box Phone**: this computer becomes a phone of your FRITZ!Box, to take and make calls. Settings ▸ Phone picks and tests the microphone and speaker.
- **New example widgets**: audio bars, audio shader, CPU cores, GPU usage, network speed, battery, disk usage, calendar, sun & moon, now playing, Wi-Fi, Twitch Live, Twitch Alert, Home Assistant, Bambu Lab printer, FRITZ!Box Internet, Calls and Phone.
- **Edit mode**: "Move widgets" in the toolbar or tray shows a drag bar, close button and resize grip on every widget. Outside edit mode the whole widget can be clicked.
- **Widgets can be resized**, and their content scales with them.
- **Widget theme and corner radius**: set in Settings ▸ Wallpaper and Widgets, for all widgets at once.
- **Widgets tab on the Configure page**: a map of your monitors with every running widget. Pick one to change its settings or close it.
- **New widgets start in a free spot** on the right of the screen, not all in the top-left corner.

**Accounts**
- **Settings ▸ Accounts**: add Twitch, Home Assistant, Bambu Lab and FRITZ!Box once, and widgets use them. Tokens are kept in the system's password store.

**Wallpapers**
- **Fjord Cave**: a new Godot wallpaper, a campfire in a cave above a fjord.
- **Godot Hello World**: the Godot example is now a spinning cube under a sunset sky, with color, speed and text settings. A good start for your own Godot wallpaper.
- **Aurora**: a new QML wallpaper. Aurora curtains in the ScreenPlay colors dance over snowy mountains and pines under a starry sky, with color, brightness and speed settings.
- **Hello World HTML and QML and Rising Embers**: the HTML, QML and particle examples got a new look. The QML ones have settings that now work, and every example scales to any screen size.
- **Godot wallpapers have settings**, and the same audio and system info as QML.
- **HTML wallpapers have settings**, on the Configure page like every other wallpaper.

**Content**
- **Edit your own content**: "Edit project settings" in the Installed menu changes the title, description, tags, preview image and the settings an item offers, with their types, ranges and starting values. Works for all content types.
- **Favorites**: the star on an item marks it as a favorite. Favorites get their own tab on the Installed page and stay on top of the list, which you can turn off in the sort dropdown.
- **More ways to sort**: the Installed page sorts by date installed, last used or most used this month. ScreenPlay keeps a local play history for this. Items now move to their new place when the order changes.
- **Show or hide content folders from the sort dropdown**: Workshop downloads, your own content and the examples each have a checkbox there, the same ones as in Settings.

**Workshop**
- **Updates publish your local copy**: "Update Workshop Content" now uploads the editable copy in your own content folder, with its title, description, tags and preview image. It used to upload the Workshop download, so edits never reached the Workshop. Without a local copy the button is disabled and says why.
- **See what an update changes**: the file list on your Workshop item page marks the files your local copy added, changed or removed since the Workshop version, and sums them up at the top. Without changes, "Update Workshop Content" is disabled. Items with changes to upload get a gold label in your profile list. After you publish, Steam downloads the new version right away, and the page and your profile list show it.
- **Copy to My Content**: on the page of your own Workshop item, this turns the download into a local copy you can edit, for example on a new PC.
- **Type and source icons on Installed cards**: a card shows its content type and whether it is your editable local copy or a read-only Workshop download. Hover an icon to see its name. The Workshop item page uses the same labels.
- **Filter tabs**: Workshop search and your Steam profile can show All, Wallpapers, Videos, QML, HTML, Godot or Widgets. Changing the filter or sort keeps your scroll position.

**For developers**
- **`ScreenPlayIntegrations`**: new QML module for online services (`Weather`, `Twitch`, `HomeAssistant`, `BambuLab`, `FritzBox`, `SipPhone`).
- **Widget settings in `project.json`**, like wallpapers, with new `text`, `list` and `account` types.
- **`screenplaysetting` event**: HTML wallpapers get their `project.json` settings as a DOM event, with `window.screenplaySettings` holding the current values.
- **`"fpsLimit"` in `project.json`** caps the frame rate a wallpaper needs. It applies while you have not picked an FPS for that wallpaper, and a lower global FPS setting still wins. Aurora uses 12 and Rising Embers 30.
- **Plain `.frag` and `.vert` shaders work in QML wallpapers and widgets.** ScreenPlay compiles them when the content loads and again when you save one, so `ShaderEffect` can point at the `.frag` file and you no longer need Qt's `qsb` tool.
- **`SPWidget --standalone`** runs a widget without ScreenPlay; `Tools/run_widget.py` wraps it.
- **UI tests reach widget and wallpaper windows**, and can profile, inspect, live-preview and record a run.
- **`Tools/build.py`** builds dev presets incrementally, single targets with `--target`, and summarises errors with `--log`.
- **Unit tests are not in the default build** any more. Build one by name or all with `screenplay_tests`.
- **`--isolated-appdata` runs** no longer connect to a ScreenPlay that is already open.
- **Agent guides** are now `AGENTS.md`, and the project skills in `.claude/` are tracked.

#### Fixed

**Wallpapers & widgets**
- **Video wallpapers fast forwarded after the PC woke from sleep** on Windows.
- **The fade when a wallpaper starts or closes stuttered** with a low FPS limit. Fades now always run at full frame rate.
- **The wallpaper disappeared after the PC woke from sleep** on Windows, or when Explorer restarted. It now comes back on its own.
- **Widgets came to the front** on Windows and macOS. They now stay below your app windows. On Linux they are frameless and out of the taskbar.
- **Widgets and wallpapers kept running** after ScreenPlay let go of them.
- **A widget closed with its close button came back** on the next start.
- **HTML widgets never appeared.**
- **Widget and wallpaper settings**: checkboxes saved the opposite, sliders only knew whole numbers, and text values broke the widget.
- **Example widgets**: wrong Analog clock times, wrong Weather icons, missing Hacker News points, Year countdown too small.
- **Logs lost their last lines** before a crash or close.
- **Old log files piled up.** Logs nothing wrote to for 30 days are now deleted.
- **A timeline section that failed to load** left hours without a wallpaper. The next section now fills the gap.

**System info**
- **Wrong values**: a network speed spike at start, overlapping uptime units, drives shown as read-only, and the wrong GPU name.

**Workshop**
- **Workshop search**: changing the sort dropped your search text, pressing Enter reset the sort, and quoted tag searches went wrong after the first page.
- **Profile could stay empty** when you opened it while another Workshop request was running.
- **Workshop downloads can be removed from Installed**: "Remove via Workshop" could not be clicked. "Unsubscribe and Remove" now does both, so Steam does not download the item again.
- **Removing an item with subfolders** left its folder behind, and it came back in Installed.
- **Long Workshop titles** ran off the banner. They now end in "...".
- **A failed Workshop upload got stuck** with no reason given. Each item now says in plain words why Steam rejected it, and the upload page ends with a Finish button instead of the "Upload Complete" screen. An item without a preview image is stopped before it reaches Steam.

**App**
- **A PC crash while saving could break the wallpaper settings**, and the app then started with an empty timeline. Saving is now crash-safe, and a broken file is reset to one full-day timeline.
- **Loading the Installed list could crash the app.**
- **Installed right-click menu**: right clicking another item while the menu was open kept it at the old spot. It now moves to the new item.
- **The Steam version could not find the Workshop folder** outside a Steam library. The "no content folder" popup now helps you pick one.
- **Settings ▸ Set save location** saved the wrong folder.
- **Refreshing the monitor list** hid the wallpaper previews.
- **Create wizards**: the scrollbar covered the content and tags were off-centre.
- **Workshop pages faded to white** in the dark theme.
- **Tray menu icons were missing** on macOS 27.

#### Removed
- **The AV1 "Mantissa.Xyz Loop 091" example video**: at 137 MB it was too big to ship. It stays in the repo for the video tests.
- **The "Configure Content" button**: the Configure tab replaces it.
- **`SearchType.Scene`**: use `QML`, `HTML` or `Godot`.
- **WMI dependency** of `ScreenPlaySysInfo`. `CPU.socketDesignation` is now always empty.

#### Changed
- **Configure tab**: content settings are a page instead of a popup. Wallpaper settings are one compact list next to the timeline.
- **The Configure tab glows** while a wallpaper or widget runs, and lights up when one starts.
- **All Pro features are free for everyone** until the public 1.0 release, and always on Linux. A rocket button on the timeline and Godot wallpapers explains this, and so does the Pro window.
- **Installed tabs**: Video, QML, HTML and Godot wallpapers each get a tab, and switching tabs is smoother.
- **Installed right-click menu**: when an item can't be edited or removed, the menu says so instead of showing a blank row. "Open Workshop Page" only shows for Workshop items.
- **Content folders in Settings**: Steam Workshop downloads, your own content and example content are listed with their paths, each with a checkbox to show it in the Installed tab.
- **Your own content has its own folder**: Steam builds no longer save new wallpapers and widgets in the Workshop folder. Your items there move once to the new folder, with a progress bar, your timelines follow, and items you uploaded stay editable.
- **Example widgets redesigned**: one compact look that works in light and dark. Weather, Analog clock (now a world clock), System stats, Hacker News, The Guardian and xkcd got new layouts.
- **Create ▸ Example Content**: now "Start from an Example", a grid of cards with big previews. "Add" copies an example into your library to edit it.
- **Widget look**: widgets and wallpapers use the app's theme. Windows 11 and macOS widgets get a native blurred, rounded background.
- **"Close all" keeps widgets closed** after a restart.
- **Settings page**: a sidebar jumps to any section.
- **Pro window**: new look. Pro owners see a thank-you.
- **Workshop background**: the featured image fades in from below, with a soft blurred vignette at the edges in the image's own colors.
- **Quitting** shows a closing screen.
- **Error popup**: a new button copies the error messages, to paste them into a forum post.
- **App settings are an INI file** next to `profiles.json` instead of the Windows registry. Old settings are not migrated.
- **`ScreenPlayWeather` is now `Weather`** in `import ScreenPlayIntegrations`.
- **`CPU.l2CacheSize` and `l3CacheSize`** are now the size of one cache, in bytes.

#### Build & dependencies
- **Qt 6.12.0** with Qt WebEngine 6.140.0. aqt is pinned to [aqtinstall#1048](https://github.com/miurahr/aqtinstall/pull/1048) until it is merged.
- **New dependencies**: QtKeychain 0.17.0 (Linux needs `libsecret`), paho-mqtt, libre 4.10.0, speexdsp 1.2.1 and Qt Multimedia.
- **Linux CI uses prebuilt images** for Ubuntu 26.04, Fedora 44 and Arch.
- **Setup scripts** for Windows (`setup_windows.ps1`) and macOS (`setup_mac.sh`).
- **Godot build output stays in the build folder.** Delete an old `ScreenPlayGodotWallpaper/lib/` folder by hand.
- **ccache** is used when installed. **clang-format 22** in CI.
- **Visual Studio 2019** is no longer supported.
- `setup.py --no-debug-symbols` skips Qt's debug symbols. `check_format_qml.py --check` no longer touches your files.
- **Steamworks SDK 1.65**.
- **chuck_tester 0.2** and **vcpkg** updated.
- `steam_publish.py` shows the Steam Guard prompt, no longer prints the password and can use the saved steamcmd login.

## [!122](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/122) Fix widgets restarting after sleep

#### New
- **Detailed logs**: a new switch in the settings writes debug messages into the log. Wallpapers and widgets pick it up the next time they start. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))
- **Clear all logs**: a button next to "Show Logs" deletes all log files. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))
- **Headline for QML, HTML and website wallpapers** above their settings on the Configure page, like video and Godot have. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))

#### Fixed
- **Widgets after sleep**: waking the PC no longer restarts healthy widgets. That left the old widget running and ended in a "failed to restart" popup. ([`d569b7f6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d569b7f6))
- **Hung widgets**: a widget that stops responding is closed before its replacement starts, so it no longer shows twice. ([`d569b7f6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d569b7f6))
- **Wrong wallpaper controls**: the Configure page could show the controls of another timeline section's wallpaper type, such as Godot controls for a QML wallpaper. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))
- **Set color** opens on the current color, no longer on white. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))

#### Changed
- **Start and restart errors say why**: when a wallpaper or widget quits, the error names the reason, such as "It could not be placed behind the desktop icons." or its error code. ([`d569b7f6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d569b7f6))
- **One log file**: wallpapers and widgets no longer write their own log files. Their messages are in the app log with their level, category and the content's title, also when they fail before connecting. ([`d569b7f6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d569b7f6)) ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))
- **Less log output**: release builds log no debug messages unless "Detailed logs" is on or `QT_LOGGING_RULES` enables them. ([`2bfdbd11`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2bfdbd11))
- **Wallpapers and widgets are child processes** of the app, no longer detached. Only the Godot wallpaper on macOS still starts detached. ([`d569b7f6`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/d569b7f6))

## [!123](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/123) Translate the whole app and add 16 languages

#### New
- **16 new languages**: Japanese, Traditional Chinese, Ukrainian, Latin American Spanish, Czech, Portuguese (Portugal), Indonesian, Swedish, Danish, Norwegian, Finnish, Hungarian, Romanian, Greek, Bulgarian and Thai. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **Workshop and shared dialogs are translated.** They were English in every language before. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **`translation` skill and `Tools/translation_json.py`**: glossary and context for translators, and export, import and check of one language's strings. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))

#### Fixed
- **System language on first start**: a system set to Austrian German, Mexican Spanish or Hong Kong Chinese started in English. The app now follows the display language, not the regional format. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **Translations**: all languages are complete and the existing ones are reviewed. Wrong terms such as a translated "Steam" or "ScreenPlay" are gone. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **English plurals**: "Stopping 1 wallpaper(s)…" reads "Stopping 1 wallpaper…". ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **Typos** in English texts. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))

#### Changed
- **Translation files are named by language**: `ScreenPlay_de.ts`, no longer `ScreenPlay_de_DE.ts`. `es` is Latin American Spanish, `es_ES` Spain, `pt` European Portuguese, `pt_BR` Brazil, `zh_Hans` and `zh_Hant` Chinese. `ScreenPlay_en.ts` replaces `ScreenPlay_.ts`. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))
- **`Tools/update_translations.py`** also scans `ScreenPlayCore` and `ScreenPlayWorkshop` and skips `ThirdParty`. ([`2da0b63a`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/2da0b63a))

## [!125](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/125) Fix the light theme and keep colours in one place

#### New
- **`Colors` and `DangerButton`** in `ScreenPlayCore`: the one place for colour codes, and one red button for close, remove and reset actions. `AGENTS.md` has the colour rule. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))

#### Fixed
- **Light theme**: unreadable text on the Community news, the Workshop and the Workshop profile, an invisible GitHub icon in About, and a tinted main tab bar. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))
- **Monitor preview on Configure** came up too small and only grew after a click on the timeline. It now fits its box and sits centred. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))
- **Widget minimap** shows the wallpaper that runs behind the widgets, no longer the timeline section last selected on the Wallpaper tab. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))
- **Installed drawer**: a long headline, as in German, no longer pushes the monitor and preview to the right. The timeline gets more room. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))

#### Changed
- **Close, remove and reset buttons** look the same everywhere: flat, red, with an X. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))
- **Timeline handles** are easier to see on the light theme. ([`efebd16d`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/efebd16d))

## [!120](https://gitlab.com/kelteseth/ScreenPlay/-/merge_requests/120) Close the wallpaper when it cannot be placed on the desktop

#### Fixed
- **Invisible wallpaper on Windows**: a wallpaper that could not be placed behind the desktop icons kept running with nothing on screen. It now closes, so ScreenPlay restarts it and reports the failure. ([`74712652`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/74712652))

#### Changed
- **Graphics API errors**: a wallpaper whose graphics API cannot be started closes, and the error says to choose another one in the settings. ([`4ce2ad4f`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/4ce2ad4f))
- **Wallpaper log on Windows**: the log names the Windows build, the screens, the graphics API, the rendered frames and the desktop window tree, to find out why a wallpaper is not shown. ([`74712652`](https://gitlab.com/kelteseth/ScreenPlay/-/commit/74712652))
