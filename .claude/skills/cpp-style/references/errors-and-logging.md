# Errors and logging

How ScreenPlay reports failure, and which return type to reach for.

## Choosing a return type

Go down this list and stop at the first one that carries enough:

**1. `bool` — the caller only branches.**

```cpp
bool Util::writeJsonObjectToFile(const QString& absoluteFilePath, const QJsonObject& object, bool truncate)
{
    if (!configTmp.open(openMode)) {
        qCWarning(coreUtil) << "Could not open out file!" << configTmp.errorString();
        return false;
    }
    ...
    return true;
}
```

The reason it failed is already in the log; the caller does not need it as a
value.

**2. `std::optional<T>` — "maybe a value", absence needs no explanation.**

```cpp
std::optional<QJsonObject> Util::openJsonFileToObject(const QString& path) const
{
    auto jsonString = openJsonFileToString(path);
    if (!jsonString.has_value())
        return std::nullopt;
    ...
}
```

Note the inner failure already logged; this layer does not log again.

**3. `std::expected<T, E>` — the caller must know *why*.**

`GifOptimizer` uses this because the caller picks a different strategy per
failure kind:

```cpp
std::expected<GifOptimizeResult, GifOptimizeError> GifOptimizer::optimize(...);
std::expected<qint64, QString> GifOptimizer::tryEncode(...);
```

Use it when a *program* reacts to the error, not just a human reading the log.

**4. `Result` — QML must see the outcome.**

`ScreenPlay::Result` (`ScreenPlayCore/util.h`) is a `Q_GADGET` carrying
`success`, `status` and `message`, so QML can show the failure to the user:

```cpp
QCoro::Task<Result> ScreenPlayManager::shutdown();
...
const Result result = co_await m_screenPlayManager->shutdown();
```

It also has `toString()` for log lines. Reach for it at the QML boundary and for
the coroutine chain behind it — not for internal helpers, where it is heavier
than the job needs.

## Logging

### Categories are file-local

Declare the category at the top of the `.cpp`, after the includes. There are no
`Q_DECLARE_LOGGING_CATEGORY` declarations in headers anywhere in this repo, and
adding one would let an unrelated module log into your category.

```cpp
Q_LOGGING_CATEGORY(screenPlayTimelineManager, "screenplay.timeline.manager")
```

Naming: the C++ symbol is `camelCase`, the string is dotted lowercase starting
with `screenplay.`, then the module and the thing:

| Symbol | String |
|---|---|
| `app` | `screenplay.app` |
| `screenPlayManager` | `screenplay.manager` |
| `screenPlayTimelineManager` | `screenplay.timeline.manager` |
| `coreUtil` | `screenplay.core.util` |
| `coreProcess` | `screenplay.core.process` |

`ScreenPlayCore` prefixes its symbols with `core` so they stay distinguishable
when a wallpaper process and the manager log into the same file.

### Level

- `qCDebug` — flow detail, off in release.
- `qCInfo` — a thing the user might want to see in a bug report.
- `qCWarning` — recoverable: a null input, an unexpected size, a parse failure,
  a fallback that kicked in.
- `qCCritical` — unrecoverable in this path: a file that will not open, a
  wallpaper that failed to start and is being dropped.

### Where to log

**At the point of failure, once.**

```cpp
if (!m_screenPlayTimelineManager.startWallpaper(...)) {
    qCCritical(screenPlayTimelineManager)
        << "Failed to start new wallpaper for monitor" << monitorIndex << "- dropping it";
    continue;
}
```

The caller checks the return value and moves on. Re-logging the same failure at
every level up the stack turns one real problem into five lines that look like
five problems.

The mirror of that rule: **an unexpected early return with no log at all is the
defect to look for.** A silent `return {}` or `return false` on a path that
"should not happen" is how a wallpaper disappears with nothing in the log.

### Log output crosses processes

Wallpaper and widget processes redirect their log output back to the manager
over the SDK connection, JSON-wrapped as `redirectedLog` so arbitrary log text
cannot corrupt the IPC frame stream (`ScreenPlaySDK/AGENTS.md`). Two
consequences:

- Do not build log lines that assume they only reach a local console.
- Do not add a logging path that writes to the socket directly; go through the
  existing handler in `LoggingHandler` / `ScreenPlaySDK`.

## Asserts

`Q_ASSERT` is for invariants that a *programmer* can violate and that testing
will catch — not for runtime conditions like a missing file or a failed process
start. Those get a log and a graceful return, because they happen on user
machines where asserts are compiled out.
