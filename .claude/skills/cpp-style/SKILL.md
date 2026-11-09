---
name: cpp-style
description: 'ScreenPlay C++23 / Qt 6 conventions. Load before writing, editing, refactoring or reviewing any .h or .cpp in this repo, and before proposing C++ in a plan or an answer. Covers the SPDX header, moc includes, QObject and QML exposure, Q_PROPERTY, ownership, threads and coroutines, logging categories, error handling (bool / std::optional / std::expected / Result), containers, platform guards and qdoc placement. It does not replace qt-qml: load qt-qml before editing any .qml file. Generic Qt practice comes from the qt-development-skills plugin. Not for CMake-only or Python-only work.'
---

# ScreenPlay C++ style

C++23 (`CMAKE_CXX_STANDARD 23`), Qt 6, clang-format WebKit (`.clang-format`).

This file **describes the code that is already here**. It is a map, not a wish
list. Where existing code disagrees with a line below, assume this file is stale
and fix the file — do not "fix" the code.

## Read this first: no blanket rules

ScreenPlay is a one-person project. Consistency helps; dogma does not. Nothing
below is an "always X" rule, and a review must not be run as one.

- **`auto` is a judgement call, never a policy.** Use it when the type is
  obvious from the right-hand side, or too long to be worth typing — `const auto
  result = co_await ...`, iterators, `QJsonObject` lookups. Write the real type
  when it carries information the reader needs — `ContentTypes::InstalledType
  type = ...`, `const QString absoluteFilePath = ...`. Both forms appear in this codebase on
  purpose. **Never rewrite one into the other**, in either direction.
- Same for `const`, `constexpr`, trailing return types, `[[nodiscard]]` and
  designated initializers: reach for them where they make the code clearer, leave
  them out where they are noise. Do not sweep the codebase adding them.
- **Don't touch code you aren't otherwise changing.** A diff that is 90 % style
  churn hides the 10 % that matters, and there is no second reviewer to catch it.
- Prefer the boring, greppable version over the clever one. You will be the one
  reading it in two years.

## Mechanical rules — these really are absolute

1. **SPDX header on line 1** of every `.h`/`.cpp`:
   `// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only`
   The dual license only works if every file carries it.
   `uv run Tools/check_license_header.py` verifies it.
2. **`#pragma once`** in headers, never include guards.
3. **Every `.cpp` defining a `QObject` ends with its moc include** —
   `#include "moc_screenplaymanager.cpp"` as the last line. Missing it breaks the
   build or silently drops the metaobject.
   `uv run Tools/check_moc_includes.py -a` inserts it.
4. **clang-format before committing** — `uv run Tools/check_format_cpp.py`.
   CI's `check` stage runs it with `--check` (Clang 22) and fails on any diff.
5. **`namespace ScreenPlay`** wraps everything. No `using namespace` in headers.

## Files and naming

- Headers live in `<Module>/inc/public/<Module>/`, sources in `<Module>/src/`.
  Include across modules with the module prefix:
  `#include "ScreenPlayCore/util.h"`.
- **File names are the lowercased class name**: `ScreenPlayManager` →
  `screenplaymanager.h` / `.cpp`. Header-only macro and helper headers are the
  exception and keep PascalCase (`PropertyHelpers.h`, `HelpersCommon.h`).
- Classes `PascalCase`, functions and variables `camelCase`, members `m_`,
  file-scope statics `s_`. No `get` prefix: `name()`, not `getName()`.
- Enums are `enum class` with `Q_ENUM`. See `contenttypes.h` for the pattern.

## QObject, QML and properties

ScreenPlay **uses Qt's object model as intended** — this is where it differs most
from stricter C++ house styles:

- **Every `Q_OBJECT` class carries
  `Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")`** right after `Q_OBJECT`
  / `QML_ELEMENT`, whether or not it has an enum today. QML then has to write
  `ContentTypes.InstalledType.VideoWallpaper` instead of getting the values
  dumped into the class scope, where two enums with the same value name
  collide silently. Adding it up front means an enum added later is already
  scoped. Older classes without it get it when they are next touched, not in a
  sweep.
- `explicit Foo(QObject* parent = nullptr)` is the normal constructor.
  **Qt parent ownership is used here and is fine.**
- Declare properties in full, with `FINAL`:
  `Q_PROPERTY(int activeWallpaperCounter READ activeWallpaperCounter WRITE setActiveWallpaperCounter NOTIFY activeWallpaperCounterChanged FINAL)`.
  For plain forwarding properties the `W_PROPERTY` / `R_PROPERTY` / `C_PROPERTY`
  macros in `ScreenPlayCore/PropertyHelpers.h` generate member, getter, setter and
  signal in one line — use them when there is no custom logic.
- Access-specifier order in a header: `public` → `public slots` → `signals` →
  `private slots` → `private` (functions) → `private` (data).
- Register types **declaratively**: `QML_ELEMENT`, `QML_SINGLETON`,
  `QML_VALUE_TYPE` (for a `Q_GADGET` QML reads as a value), all collected by
  `qt_add_qml_module`. `qmlRegisterSingletonInstance` appears only in the
  wallpaper and widget `main.cpp`, where the platform window class is picked at
  runtime. There is no `setContextProperty` anywhere.
- Signals use `emit` (not `Q_EMIT`), and `Qt::SingleShotConnection` for one-shot
  handlers instead of a manual disconnect.
- `Q_INVOKABLE` for anything QML calls. Async work QML awaits returns
  `QCoro::QmlTask`; the C++ coroutine behind it is a private
  `QCoro::Task<Result>` member function.
  **Those coroutine parameters are by value on purpose** — a capturing lambda
  coroutine dangles after the first `co_await`. `screenplaymanager.h` records
  why at the member; don't "optimise" them into `const&`.
- A member coroutine also holds a raw `this` across every `co_await`. That is fine
  for app-lifetime objects (`ScreenPlayManager`, `App`). On an object that can be
  destroyed while suspended, take a `QPointer` to it before the await and check
  it after.

Full examples, and the ScreenPlay-specific QML conventions:
[references/qml-and-qobject.md](references/qml-and-qobject.md). Generic Qt/QML
practice comes from the `qt-development-skills` plugin (`qt-qml`,
`qt-cpp-review`, `qt-qml-review`). This skill only records where ScreenPlay is
specific or differs.

## Ownership and lifetime

- `std::shared_ptr<T>` for the long-lived services injected into several owners
  (`GlobalVariables`, `Settings`, `MonitorListModel`, `ErrorManager`).
- `std::unique_ptr<T>` for exclusive ownership (`m_server`, unconnected SDK
  clients).
- `QPointer<T>` for **non-owning** references to a `QObject` that may die first —
  `QHash<QString, QPointer<ScreenPlayExternalProcess>> m_links`. Pair it with a
  `destroyed()` connection when the container must not keep stale entries.
- Plain value members for what the class fully contains (`Util m_util;`,
  `QTimer m_saveLimiter;`).
- `new` appears exactly once, for the `App` singleton in `app.cpp`. Everywhere
  else: smart pointers, values, or Qt parenting.

## Errors and logging

Pick the lightest thing that tells the caller what it needs:

| Return | Use when |
|---|---|
| `bool` | Simple success/failure the caller only branches on |
| `std::optional<T>` | "Maybe a value", where absence needs no explanation |
| `std::expected<T, E>` | The caller must know *why* it failed (see `GifOptimizer`) |
| `Result` (`util.h`) | **QML** must see success + status + message |

Every unexpected path logs before it returns. Categories are **file-local**,
declared at the top of the `.cpp`, never in a header:

```cpp
Q_LOGGING_CATEGORY(screenPlayManager, "screenplay.manager")
...
if (!configTmp.open(openMode)) {
    qCWarning(screenPlayManager) << "Could not open out file!" << configTmp.errorString();
    return false;
}
```

`qCWarning` for recoverable, `qCCritical` for unrecoverable. Log at the point of
failure — callers check the return value and do not re-log.

Details: [references/errors-and-logging.md](references/errors-and-logging.md).

## Containers and C++23

- **Qt containers are idiomatic here.** `QVector`, `QList`, `QHash`, `QString`,
  `QJsonObject` — use them freely, especially anything crossing into QML or a Qt
  API. There is no std-only mandate. In Qt 6 `QVector` is an alias for `QList`;
  the codebase mostly spells it `QVector`. Either is fine — never rename one to
  the other.
- Qt 6 sizes and indices are `qsizetype`, not `int`. New code keeps them as
  `qsizetype` (or uses range-for) rather than narrowing into `int`.
- Range-for over a non-`const` Qt member container wraps it in `std::as_const`,
  or the loop can detach (deep-copy) the shared data. `screenplaymanager.cpp`
  does this.
- `std::ranges` algorithms work on Qt containers and are used
  (`std::ranges::find_if` in `screenplaytimelinemanager.cpp`). Prefer them to
  hand-written search loops.
- Use `std::` containers where the type is genuinely internal and never meets Qt
  (`std::vector<std::unique_ptr<SDKConnection>>`), and **always** in code that
  must stay Qt-free.
- **`ScreenPlayCoreIpcLib` (`ipcframebuffer.h`) is Qt-free on purpose** — the same
  source compiles into the Godot GDExtension wallpaper, which cannot link Qt.
  A Qt include there breaks the Godot build. `std::` only — and note the target is
  pinned to `cxx_std_17` (`ScreenPlayCore/CMakeLists.txt`), so C++20/23 features
  are not available in that one file either.
- C++23 is available and used: `std::expected`, coroutines (`co_await` via
  `QCoro`), `std::optional`, `std::ranges`, `std::format` (in Qt-free code),
  structured bindings. Use them where they are the clearest option, not to
  demonstrate that they exist. `std::to_underlying` beats `static_cast<int>` for
  an `enum class`.
- A function returning `std::expected` gets `[[nodiscard]]`, as
  `GifOptimizer::optimize` does. Ignoring the return value silently drops the
  error, and that is the one case where the attribute always pays for itself.

## Threads

- Worker lambdas (`QtConcurrent::run`) **capture values, not `this`**. They
  compute and return a result, and the owner applies it on its own thread
  through a `QFutureWatcher` or a `co_await`. The pattern to copy is
  `ScreenPlayWorkshop/src/installedlistmodel.cpp` (`loadInstalledContent`).
- Never mutate a model or touch a `QFileSystemWatcher` from a worker thread. The
  QML view reading the model lives on the GUI thread.

## Cross-process and cross-platform

ScreenPlay is a **multi-process** app, and most real bugs live at its seams.

- A wire-format change touches **both** `ScreenPlaySDK` (client, linked into
  every wallpaper) and `SDKConnection` (manager). Ship them together, and
  remember the Godot GDExtension wallpaper speaks the legacy `;`-terminated
  dialect that must keep working. `ScreenPlaySDK/AGENTS.md` lists the traps;
  `tst_sdk` covers them.
- All framing goes through `ScreenPlay::IpcFrameBuffer`. Never parse `readAll()`
  directly — local sockets coalesce and split frames.
- **Prefer a runtime platform check to `#ifdef`** when the code compiles on every
  platform anyway: `QOperatingSystemVersion::currentType() ==
  QOperatingSystemVersion::Windows` / `MacOS` (as `util.cpp` does). Every branch
  then gets compiled, and with it type-checked, on every platform, so a typo in
  the macOS branch can't hide until the macOS build. Keep `#ifdef` for code that
  only compiles on one platform: platform headers (`qt_windows.h`, Cocoa),
  platform-only APIs or symbols, and `.mm` files.
- Where an `#ifdef` is needed, use Qt's macros only: `Q_OS_WIN`, `Q_OS_MACOS`,
  `Q_OS_LINUX` (`Q_OS_WINDOWS` also occurs; `Q_OS_MAC` is deprecated; prefer the first three
  in new code). Never `_WIN32`, `__APPLE__` or `__linux__`.
- Centralised platform helpers already exist — `Util::ffmpegExecutable()`,
  `Util::isFFmpegBundled()`, `Util::bundledExampleContentPath()`,
  `applyGraphicsApi()`. Use them instead of adding another `#ifdef` block.

## Documentation and comments

- **qdoc, and only where it earns its place.** The docs are generated
  (`Docs/config.qdocconf`), so syntax matters: `/*! \brief ... */` blocks, `\a`
  for parameters, `\c` for code, `\sa`, `\return`.
- **Placement follows the code**: the `\class` / `\brief` block sits in the
  header above the class (`projectfile.h`, `contenttypes.h`); a function's doc
  sits above its **definition in the `.cpp`** (`util.cpp`). Non-obvious members
  and enum values are documented inline in the header.
- Simple getters, setters and obvious one-liners need no doc. A doc that restates
  the signature is worse than none.
- **Ordinary comments explain the non-obvious *why* only** — a real gotcha, a
  workaround, a constraint the next reader cannot infer. Never narrate what the
  code does. This is the root `AGENTS.md` rule. The examples worth imitating are
  the `m_links` and coroutine-parameter comments in `screenplaymanager.h`: they
  record a decision a future reader would otherwise undo.

## Tests

- Unit tests are `tst_*` Qt Test executables under `<Module>/tests/` or
  `<Module>/src/`, built when `SCREENPLAY_TESTS=ON` (on for all dev presets) and
  run directly (they are not registered with ctest). How, and how to capture
  their output: the `build-and-test` skill.
- Anything touching the profile must pass `--isolated-appdata`, or the test run
  destroys the real `profiles.json`.
- UI/integration coverage is the chuck_tester WebSocket framework — see the
  `chuck-testing`, `chuck-repair` and `tester-integration` skills.

## Before you call it done

Not a ceremony — just the things that actually break:

- [ ] SPDX header on every new file
- [ ] New `QObject` `.cpp` ends with its `moc_*.cpp` include
- [ ] New `Q_OBJECT` class has `Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")`
- [ ] `uv run Tools/check_format_cpp.py` clean (CI gate)
- [ ] Every unexpected early return logs `qCWarning` / `qCCritical` first
- [ ] No worker-thread lambda touches `this`, a model, or a watcher
- [ ] No Qt crept into `ipcframebuffer.h` / `ScreenPlayCoreIpcLib`
- [ ] An SDK wire-format change touched both sides and `tst_sdk` still passes
- [ ] The diff contains no unrelated reformatting or renaming
