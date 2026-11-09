# Review aspects — mission briefs

One brief per aspect from `SKILL.md` Step 3. Each names what the agent hunts and
the ScreenPlay-specific traps that make it worth a pass. Give an agent the brief
plus the diff for the files it covers — not the whole branch.

Every brief inherits the same two constraints:

- **`cpp-style` and the nearest `AGENTS.md` win.** A candidate that contradicts
  them is dropped, not reported. Read the module's `AGENTS.md` first —
  `ScreenPlayCore/`, `ScreenPlaySDK/`, `ScreenPlayWallpaper/`, `ScreenPlayWorkshop/`
  and `Tools/` each have one.
- **Report only what you verified in the file**, with `file:line`.

---

## `code` — correctness and house style

Always runs. Hunts real defects: wrong logic, off-by-one, a null that can be
null, a resource that leaks on the early-return path, a signal connected twice, a
member read before it is initialised.

House-style checks worth making (all from `cpp-style`):

- New `QObject` `.cpp` missing its trailing `#include "moc_*.cpp"`.
- New `Q_OBJECT` class missing `Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")`
  (Suggestion; an existing class the MR only edits is not a finding).
- An unexpected early return with no `qCWarning`/`qCCritical` before it.
- Qt creeping into `ipcframebuffer.h` / `ScreenPlayCoreIpcLib` — that source also
  compiles into the Godot GDExtension, which cannot link Qt. The target is also
  `cxx_std_17`, so a C++20/23 feature there fails to build only in the Godot job.
- An enum gaining a value without its fan-out being updated. `contenttypes.h`
  documents its own: `Util::getInstalledTypeFromString`, `ContentTypes::toString`,
  the `is*()` helpers. A missing case is silent, not a compile error.
- A model role added to the enum but not to `roleNames()` and `data()`.
- Unrelated reformatting or renaming mixed into the diff.

- A new function returning `std::expected` without `[[nodiscard]]`, or a caller
  that discards one.

**Do not** report: `auto` versus explicit types, `const`/`constexpr` that could
be added, Qt containers, `QVector` versus `QList` (the same type in Qt 6),
`QStringLiteral` versus `u""_s`, `emit`, `QObject* parent`, trailing return
types, or `int` holding a `qsizetype` in code the MR did not write. Those are
deliberate or harmless — see the "no blanket rules" section of `cpp-style`.

---

## `qt` — Qt API correctness

Runs via the `qt-cpp-review` skill (`qt-development-skills` plugin). Invoke it
with the Skill tool, take its Phase-2 missions, and launch them in the same
parallel batch as the other aspects.

Then filter its output hard. The plugin does not know this project, so it will
propose things ScreenPlay has decided against. Drop anything that:

- tells you to remove `QObject* parent` or Qt parent ownership,
- prefers `std::` containers over `QVector`/`QList` in Qt-facing code,
- wants the coroutine `*Task` parameters changed from by-value to `const&` —
  they are by value so they live in the coroutine frame and survive `co_await`;
  `screenplaymanager.h` says so at the declaration,
- flags the `QPointer` + `destroyed()` pattern in `m_links`.

What is genuinely worth keeping from it: destructor/disconnect ordering, model
`begin*`/`end*` pairing, threading and object affinity, `QObject` lifetime across
process teardown.

ScreenPlay-specific traps to hunt yourself (the rules are in `cpp-style`):

- **A `QtConcurrent::run` lambda capturing `this`** and then mutating a model,
  emitting a model signal, or touching a `QFileSystemWatcher` off the GUI
  thread. **Critical** when a QML view reads that model: it races the view and
  crashes intermittently. The correct shape is values in, result out, applied
  via a `QFutureWatcher` (`ScreenPlayWorkshop/src/installedlistmodel.cpp`).
- **A member coroutine on a short-lived object** that uses `this` after a
  `co_await` with no `QPointer` guard. App-lifetime objects (`ScreenPlayManager`,
  `App`) are exempt.
- A range-for over a non-`const` member Qt container on a hot path without
  `std::as_const`. Report it only when the path is actually hot.

---

## `qml` — QML correctness

Runs via the `qt-qml-review` skill, same batching rule. It owns the generic
modern-QML rules. Filter its output to **new and changed** QML: legacy files
predate required properties and typed functions, so a finding on code the MR did
not touch is dropped. Untyped functions and `property var` are **Suggestions** at
most.

ScreenPlay-specific (see `cpp-style/references/qml-and-qobject.md`):

- A bare `console.log` with no `LoggingCategories` category, or a local
  `LoggingCategory` instead of an entry in the singleton.
- Reusable components live in `ScreenPlayCore/qml/` (`MaterialGridView`,
  `MaterialListView`, `ImageBlurContainer`, icons). A new one-off component that
  duplicates one of those is a finding.
- `publishedFileID` / `workshopid` are `uint64`. In QML they **must** be coerced
  to `String` before use — a JS double silently loses precision on a real Steam ID.

---

## `ipc` — the multi-process seam

The highest-value aspect in this repo, because a break here is invisible until a
wallpaper silently vanishes. Read `ScreenPlaySDK/AGENTS.md` before starting.

- **Both sides or neither.** A wire-format change must touch `ScreenPlaySDK`
  (client, linked into every wallpaper and widget) *and* `SDKConnection` (manager).
  One side alone is **Critical**.
- **The legacy dialect must keep working.** Two frame kinds coexist: JSON objects
  (`{...}`, brace-matched) and `;`-terminated text (`ping;`, `appID=...,type;`).
  The Godot GDExtension wallpaper speaks the legacy one. Dropping it breaks Godot
  wallpapers with no compile error.
- **All framing goes through `IpcFrameBuffer`.** Any new code parsing
  `m_socket.readAll()` directly is a finding: local sockets coalesce writes into
  one `readyRead` and split single frames across packets.
- **`sendMessage` must not block.** No `waitForBytesWritten` — a peer with a full
  pipe froze the manager's GUI thread for 30 s before.
- Log output crosses the same socket JSON-wrapped as `redirectedLog`; a new
  logging path that writes to the socket directly can corrupt the frame stream.
- `close()` is async. `sdkDisconnected` is emitted exactly once.
- A wallpaper can connect **late** (slow Godot/HTML start) or reconnect after a
  crash-restart with the same appID. Anything that assumes a connection arrives
  while its timeline section is still starting will drop it as an orphan.

Any change here should leave `tst_sdk` passing — run it, don't assume.

---

## `platform` — Windows / macOS / Linux

- Guards use Qt macros only: `Q_OS_WIN`, `Q_OS_MACOS`, `Q_OS_LINUX`. A new
  `_WIN32` / `__APPLE__` / `__linux__` is a finding.
- **A new `#ifdef` where a centralised helper exists** is the recurring one:
  `Util::ffmpegExecutable()`, `Util::ffprobeExecutable()`, `Util::isFFmpegBundled()`,
  `Util::bundledExampleContentPath()`, `applyGraphicsApi()`.
- A code path added for one OS and silently missing on the other two — especially
  in the wallpaper window backends (`WinWindow`, `LinuxX11Window`,
  `LinuxWaylandWindow`, `MacWindow`).
- `.mm` files are Objective-C++ and compile on macOS only — additions must be
  guarded in `CMakeLists.txt`.
- Path handling that assumes a separator, a drive letter, or a case-sensitive
  filesystem.
- Qt WebEngine has no D3D12 path, so HTML wallpapers fall back to software under
  DX12 — a graphics-API change has to keep that fallback intact.

---

## `errors` — silent failures

Hunts the path that fails and says nothing. See
`cpp-style/references/errors-and-logging.md` for the return-type ladder.

- A `return false` / `return {}` / `return std::nullopt` on a "should not happen"
  path with no log before it. This is the single most useful finding in the
  category: it is how a wallpaper disappears with an empty log.
- The mirror: the same failure logged at three levels up the stack, turning one
  problem into three log lines.
- A `catch` or a Steam/async callback that swallows the error.
- A return type that hides what the caller needs — `bool` where the caller must
  branch on *why* (that wants `std::expected`), or `Result` where QML never sees it.
- `Q_ASSERT` guarding a runtime condition (missing file, failed process start).
  Asserts are compiled out where users run.

---

## `tests` — coverage that pays

Not "add tests" as reflex. Ask what a regression here would cost:

- Behaviour changed that an existing `tst_*` target covers → was it run? Name the
  target: `tst_sdk`, `tst_timeline`, `tst_external_process`, `tst_GifOptimizer`,
  `tst_VideoImport`, `tst_ScreenPlay`, `tst_ScreenPlayGui`.
- A protocol, timeline, or process-lifecycle change with no test is worth
  flagging — those three have bitten before and are cheap to cover.
- A test touching the profile without `--isolated-appdata` destroys the real
  `profiles.json`. **Critical.**
- UI flows belong in the chuck_tester suites (`ScreenPlay/tests/ui/python`), not
  in a Qt Test executable.
- **A new user-facing feature with no chuck test, or a user-visible bug fix
  with no regression test, is Important.** This is the house rule in
  `build-and-test`, which also lists the exemptions. Check that the MR updated
  that skill's coverage map when it closed a gap.

---

## `changelog`

Covered in full in `SKILL.md` Step 4. The `changelog` skill owns the authoring
rules; this aspect only verifies coverage, net-effect and structure.

---

## `docs` — freshness, not volume

- A new or renamed **class or struct** with no qdoc block in the header.
- A complex or non-obvious function with no `\brief` above its `.cpp` definition.
  Simple getters and setters need none — do not flag them.
- A doc block that restates the signature. Worse than none; flag as Suggestion.
- **Module `AGENTS.md` drift** — a renamed or removed class still named there, a
  new trap that belongs there, a changed build command in `Tools/AGENTS.md` or the
  root `AGENTS.md`. Stale is **Important**; a missing entry for a significant new
  pattern is a **Suggestion**.
- A `.claude/skills/` file that now describes something that no longer exists.

---

## `license` — dual-license integrity

Covered in `SKILL.md` Step 5. Runs for contributor MRs and for any diff adding
third-party code or assets. The two Criticals: an unticked CLA checkbox, and
incoming code whose license is incompatible with commercial relicensing.

---

## `simplify` — only when asked

Explicit request, or a diff that is visibly over-built. Looks for the shorter
version that does the same thing: a helper that exists already in `Util` or
`ScreenPlayCore`, a hand-rolled property that `W_PROPERTY` covers, a hand-rolled
Steam query that `UgcQueryBuilder` covers, three near-identical branches that are
one function.

It does **not** hunt bugs, and it does not propose architecture. A solo project
pays for every abstraction twice: once to write it, once to remember why.
