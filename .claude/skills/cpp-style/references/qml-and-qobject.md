# QObject, QML exposure and properties

Worked examples for the patterns summarised in `SKILL.md`. Every snippet is
shortened from real code in this repo — follow the file references when you need
the full context.

## The shape of a QML-visible class

```cpp
// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QQmlEngine>

#include "ScreenPlayCore/util.h"

namespace ScreenPlay {

class ScreenPlayManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    Q_PROPERTY(int activeWallpaperCounter READ activeWallpaperCounter WRITE setActiveWallpaperCounter NOTIFY activeWallpaperCounterChanged FINAL)
    Q_PROPERTY(bool isMuted READ isMuted WRITE setIsMuted NOTIFY isMutedChanged FINAL)

public:
    explicit ScreenPlayManager(QObject* parent = nullptr);

    Q_INVOKABLE bool removeAllRunningWidgets(bool saveToProfile = false);
    int activeWallpaperCounter() const { return m_activeWallpaperCounter; }
    bool isMuted() const { return m_isMuted; }

public slots:
    void setIsMuted(bool isMuted);

signals:
    void activeWallpaperCounterChanged(int activeWallpaperCounter);
    void isMutedChanged(bool isMuted);

private slots:
    bool saveProfiles();

private:
    bool loadProfiles();

private:
    std::shared_ptr<Settings> m_settings;
    int m_activeWallpaperCounter { 0 };
    bool m_isMuted { false };
};
}
```

Points that matter:

- `QML_ELEMENT` registers the type with the module; `QML_UNCREATABLE("")` for
  anything QML may only *use*, never instantiate.
- `Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")` goes on **every**
  `Q_OBJECT` class, enum or not (see below).
- Trivial getters are defined inline in the header; anything with logic goes to
  the `.cpp`.
- Members initialise with braces at the declaration (`{ 0 }`), so there is no
  uninitialised state regardless of which constructor runs.
- The **last line of the `.cpp`** is `#include "moc_screenplaymanager.cpp"`.

## Enums QML can see

From `contenttypes.h`:

```cpp
class ContentTypes : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
public:
    ContentTypes(QObject* parent = nullptr);

    enum class InstalledType {
        Unknown,
        VideoWallpaper,
        QMLWallpaper,
        // ...
    };
    Q_ENUM(InstalledType)
};
```

`Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")` is what makes QML write
`ContentTypes.InstalledType.VideoWallpaper` instead of dumping the values into
the enclosing scope. It goes on every `Q_OBJECT` class, not only on the ones
that have an enum today, so an enum added later is scoped from the start.

When an enum gains a value, grep for the places that map it — `contenttypes.h`
documents its own fan-out (`Util::getInstalledTypeFromString`,
`ContentTypes::toString`, the `is*()` helpers). A new value that only exists in
the enum is a silent bug, not a compile error.

## Property macros

`ScreenPlayCore/PropertyHelpers.h` generates the whole property for the common
case:

```cpp
W_PROPERTY(QString, name)          // read + write + notify
R_PROPERTY(bool, isRunning)        // read + notify, setter stays C++-side
C_PROPERTY(QString, version)       // constant, no notify
W_PROPERTY_DEFAULT(int, fps, 60)   // with a default value
```

They expand to `Q_PROPERTY` + `m_` member + getter + `set_name()` + notify
signal, and the setter already guards against no-op writes. Use them when the
property is plain storage. Write the property out by hand as soon as the setter
needs validation, side effects, or a different signal shape — mixing a macro with
a hand-written override is harder to read than either alone.

Note the generated setter is `set_name()` (underscore), which differs from the
hand-written `setName()` convention. That is a property of the macro, not a
naming rule to copy elsewhere.

## Coroutines across the QML boundary

QML cannot await a `QCoro::Task`, so the public API returns `QCoro::QmlTask` and
delegates to a private coroutine:

```cpp
// header — public, QML-callable
Q_INVOKABLE QCoro::QmlTask removeWallpaperAt(const int timelineIndex,
    const QString sectionIdentifier, const int monitorIndex);

// header — private, the actual coroutine
QCoro::Task<Result> removeWallpaperAtTask(int timelineIndex,
    QString sectionIdentifier, int monitorIndex);
```

**The `*Task` parameters are by value deliberately.** A capturing lambda
coroutine stores its captures in a closure object that dies at the end of the
wrapping full expression; any capture read after the first `co_await` is a
dangling read. Member-coroutine parameters live in the coroutine frame instead,
so they survive every suspension point. `screenplaymanager.h` carries this as a
comment at the declaration — keep it there, and do not convert those parameters
to `const&`.

## Signals and connections

- Use the pointer-to-member `connect` form; no `SIGNAL()`/`SLOT()` strings.
- When a connection captures `this` and the sender can outlive the receiver, give
  the connect a context object so it dies with the receiver.
- A `QPointer` map entry plus a `destroyed()` connection is the pattern used for
  the live wallpaper/widget links (`m_links` in `screenplaymanager.h`) — copy it
  rather than inventing per-call null checks.

## Models

List models derive from `QAbstractListModel`, keep their backing store as a
`QVector<T>` member, and expose roles through a `roleNames()` override
(`installedlistmodel.h`, `monitorlistmodel.h`, `profilelistmodel.h`).
When you add a role, add it in **all three** places: the enum, `roleNames()` and
`data()`. `installedlistmodel.cpp` says this in its own doc block because it has
been forgotten before.

Wrap any change of the backing store in `beginInsertRows`/`endInsertRows` (or the
reset pair). Mutating the vector and emitting `dataChanged` afterwards is the
usual source of QML views showing stale or duplicated delegates.

All of that happens on the model's own (GUI) thread. A background load computes
a plain list on the worker and appends on the owner thread via a
`QFutureWatcher`. `ScreenPlayWorkshop/src/installedlistmodel.cpp` is the pattern
to follow.

## The QML side of the boundary

Generic modern-QML practice is covered by the `qt-qml` skill from the
`qt-development-skills` plugin: required properties, `ComponentBehavior: Bound`,
qualified lookups, typed functions, versionless imports, `Connections` functions,
and `Qt.binding`. Load it for QML work. The code here follows it, with one
exception: legacy files predate some of it. **Do not convert a file you are not
otherwise changing.**

What the plugin cannot know:

- **Logging goes through a category**:
  `console.log(LoggingCategories.timeline, ...)`, using the `LoggingCategories`
  singleton in `ScreenPlay/qml/`. Add a category there rather than creating a
  local `LoggingCategory`.
- **Reuse `ScreenPlayCore/qml/` components** (`MaterialGridView`,
  `MaterialListView`, `ImageBlurContainer`, icons) through `SPCore` before
  writing a one-off.
- `uint64` IDs (`publishedFileID`, `workshopid`) are coerced to `String` before
  JS touches them. A JS number is a double and loses precision on a real Steam ID.
- **Look up the Qt 6.12 docs (Qt docs MCP) before hand-writing view math.**
  Recent Qt keeps adding helpers that training data misses. Example: to scroll
  a `Flickable` to an item, use `flickToChild(item, Flickable.AlignVCenter)` /
  `positionViewAtChild` (Qt 6.11), not a `NumberAnimation` on `contentY` with
  `mapToItem` arithmetic.
