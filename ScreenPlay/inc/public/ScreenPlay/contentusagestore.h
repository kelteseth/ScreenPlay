// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QTimer>
#include <functional>
#include <optional>

namespace ScreenPlay {

struct ContentUsage {
    bool favorite { false };
    QDateTime lastUsed;
    qint64 recentSeconds { 0 };
};

/*!
    \class ScreenPlay::ContentUsageStore
    \inmodule ScreenPlay
    \brief Remembers favorites and the play history of installed content in a
    local SQLite database.

    Entries are keyed by the content folder name, not its path, so they survive
    a change of the storage path, and they are kept after an uninstall, so a
    favorite is still there when the same Workshop item is installed again.
*/
class ContentUsageStore : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    // Returns the current time in seconds since the epoch.
    using Clock = std::function<qint64()>;

    explicit ContentUsageStore(const QString& databasePath, Clock clock = { }, QObject* parent = nullptr);
    ~ContentUsageStore() override;

    ContentUsage usage(const QString& folderName) const;
    bool setFavorite(const QString& folderName, bool favorite);

    void beginSession(const QString& sessionKey, const QString& folderName);
    void endSession(const QString& sessionKey);
    void heartbeat();

signals:
    void favoriteChanged(const QString& folderName);
    void usageChanged(const QString& folderName);

private:
    struct Session {
        qint64 rowId { 0 };
        QString folderName;
        qint64 lastBeat { 0 };
    };

    bool open(const QString& databasePath);
    bool createSchema();
    void loadAll();
    void refreshPlayStats(const QString& folderName);
    std::optional<qint64> insertSessionRow(const QString& folderName, qint64 now);
    bool updateSessionEnd(qint64 rowId, qint64 now);
    bool isGap(qint64 lastBeat, qint64 now) const;
    qint64 recentWindowStart(qint64 now) const;

private:
    QString m_connectionName;
    QSqlDatabase m_db;
    Clock m_clock;
    QTimer m_heartbeatTimer;
    QHash<QString, ContentUsage> m_usage;
    QHash<QString, Session> m_sessions;
};
}
