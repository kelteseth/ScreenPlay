// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/contentusagestore.h"

#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSqlError>
#include <QSqlQuery>
#include <chrono>

Q_LOGGING_CATEGORY(contentUsageStore, "screenplay.contentusage")

namespace ScreenPlay {

namespace {
    constexpr int SCHEMA_VERSION = 1;
    constexpr qint64 RECENT_WINDOW_SECONDS = 30 * 24 * 60 * 60;
    constexpr qint64 HEARTBEAT_SECONDS = 60;
    // A timer that fired this late means the machine slept or the clock moved.
    // That time must not count as play time.
    constexpr qint64 GAP_SECONDS = 3 * HEARTBEAT_SECONDS;

    bool execLogged(QSqlQuery& query)
    {
        if (query.exec())
            return true;
        qCWarning(contentUsageStore) << "Query failed:" << query.lastQuery() << query.lastError().text();
        return false;
    }

    bool execLogged(QSqlQuery& query, const QString& statement)
    {
        if (query.exec(statement))
            return true;
        qCWarning(contentUsageStore) << "Query failed:" << statement << query.lastError().text();
        return false;
    }
}

/*!
    \brief Opens or creates the database at \a databasePath. If that fails the
    app keeps working without favorites and play history. \a clock replaces the
    system clock in tests.
*/
ContentUsageStore::ContentUsageStore(const QString& databasePath, Clock clock, QObject* parent)
    : QObject(parent)
    , m_connectionName(QStringLiteral("contentusage-%1").arg(quintptr(this), 0, 16))
    , m_clock(clock ? std::move(clock) : Clock { [] { return QDateTime::currentSecsSinceEpoch(); } })
{
    m_heartbeatTimer.setInterval(std::chrono::seconds { HEARTBEAT_SECONDS });
    m_heartbeatTimer.setTimerType(Qt::VeryCoarseTimer);
    QObject::connect(&m_heartbeatTimer, &QTimer::timeout, this, &ContentUsageStore::heartbeat);

    if (open(databasePath) && createSchema())
        loadAll();
}

ContentUsageStore::~ContentUsageStore()
{
    const QStringList sessionKeys = m_sessions.keys();
    for (const QString& sessionKey : sessionKeys)
        endSession(sessionKey);

    m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool ContentUsageStore::open(const QString& databasePath)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        qCCritical(contentUsageStore) << "The Qt SQLite driver is missing. Favorites and play history are disabled.";
        return false;
    }

    if (!QDir().mkpath(QFileInfo(databasePath).absolutePath())) {
        qCWarning(contentUsageStore) << "Could not create the folder for" << databasePath;
        return false;
    }

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(databasePath);
    if (!m_db.open()) {
        qCWarning(contentUsageStore) << "Could not open" << databasePath << m_db.lastError().text();
        return false;
    }

    // Writes run on the GUI thread. WAL with NORMAL does not fsync each commit,
    // so a heartbeat cannot stall the UI on a slow disk. A power loss can only
    // lose the last few heartbeats.
    QSqlQuery query(m_db);
    execLogged(query, QStringLiteral("PRAGMA journal_mode=WAL"));
    execLogged(query, QStringLiteral("PRAGMA synchronous=NORMAL"));
    return true;
}

bool ContentUsageStore::createSchema()
{
    QSqlQuery query(m_db);
    if (!execLogged(query, QStringLiteral("PRAGMA user_version")) || !query.next())
        return false;
    const int version = query.value(0).toInt();
    if (version > SCHEMA_VERSION) {
        qCWarning(contentUsageStore) << "Database version" << version << "is newer than this app supports:" << SCHEMA_VERSION;
        m_db.close();
        return false;
    }
    if (version == SCHEMA_VERSION)
        return true;

    if (!m_db.transaction()) {
        qCWarning(contentUsageStore) << "Could not start the schema transaction:" << m_db.lastError().text();
        return false;
    }
    const bool success = execLogged(query, QStringLiteral("CREATE TABLE favorites (folder_name TEXT PRIMARY KEY NOT NULL) WITHOUT ROWID"))
        && execLogged(query,
            QStringLiteral("CREATE TABLE sessions ("
                           "id INTEGER PRIMARY KEY, "
                           "folder_name TEXT NOT NULL, "
                           "started_at INTEGER NOT NULL, "
                           "ended_at INTEGER NOT NULL)"))
        && execLogged(query, QStringLiteral("CREATE INDEX sessions_folder_name ON sessions (folder_name)"))
        && execLogged(query, QStringLiteral("PRAGMA user_version = %1").arg(SCHEMA_VERSION));
    if (!success || !m_db.commit()) {
        m_db.rollback();
        m_db.close();
        return false;
    }
    return true;
}

void ContentUsageStore::loadAll()
{
    QSqlQuery query(m_db);
    if (execLogged(query, QStringLiteral("SELECT folder_name FROM favorites"))) {
        while (query.next())
            m_usage[query.value(0).toString()].favorite = true;
    }

    if (!execLogged(query, QStringLiteral("SELECT DISTINCT folder_name FROM sessions")))
        return;
    QStringList folderNames;
    while (query.next())
        folderNames.append(query.value(0).toString());
    query.finish();
    for (const QString& folderName : std::as_const(folderNames))
        refreshPlayStats(folderName);
}

/*!
    \brief Reads the last use and the recent play time of \a folderName from the
    database. A session that started before the recent window only counts with
    the part inside the window.
*/
void ContentUsageStore::refreshPlayStats(const QString& folderName)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT MAX(ended_at), SUM(MAX(0, ended_at - MAX(started_at, ?))) FROM sessions WHERE folder_name = ?"));
    query.addBindValue(recentWindowStart(m_clock()));
    query.addBindValue(folderName);
    if (!execLogged(query) || !query.next() || query.isNull(0))
        return;

    ContentUsage& usage = m_usage[folderName];
    usage.lastUsed = QDateTime::fromSecsSinceEpoch(query.value(0).toLongLong());
    usage.recentSeconds = query.value(1).toLongLong();
}

ContentUsage ContentUsageStore::usage(const QString& folderName) const
{
    return m_usage.value(folderName);
}

bool ContentUsageStore::setFavorite(const QString& folderName, const bool favorite)
{
    if (!m_db.isOpen() || folderName.isEmpty())
        return false;

    QSqlQuery query(m_db);
    query.prepare(favorite
            ? QStringLiteral("INSERT OR IGNORE INTO favorites (folder_name) VALUES (?)")
            : QStringLiteral("DELETE FROM favorites WHERE folder_name = ?"));
    query.addBindValue(folderName);
    if (!execLogged(query))
        return false;

    m_usage[folderName].favorite = favorite;
    emit favoriteChanged(folderName);
    return true;
}

/*!
    \brief Starts counting play time for \a folderName. \a sessionKey identifies
    the running process. Beginning a key that is already running ends its old
    session first, which is what a live wallpaper replace needs.
*/
void ContentUsageStore::beginSession(const QString& sessionKey, const QString& folderName)
{
    endSession(sessionKey);
    if (!m_db.isOpen() || folderName.isEmpty())
        return;

    const qint64 now = m_clock();
    const std::optional<qint64> rowId = insertSessionRow(folderName, now);
    if (!rowId)
        return;

    m_sessions.insert(sessionKey, Session { *rowId, folderName, now });
    m_heartbeatTimer.start();
    refreshPlayStats(folderName);
    emit usageChanged(folderName);
}

void ContentUsageStore::endSession(const QString& sessionKey)
{
    const auto it = m_sessions.constFind(sessionKey);
    if (it == m_sessions.constEnd())
        return;

    const Session session = *it;
    m_sessions.erase(it);
    if (m_sessions.isEmpty())
        m_heartbeatTimer.stop();

    const qint64 now = m_clock();
    if (!isGap(session.lastBeat, now))
        updateSessionEnd(session.rowId, now);
    refreshPlayStats(session.folderName);
    emit usageChanged(session.folderName);
}

/*!
    \brief Moves the end of every running session to now, so a crash of the app
    or a power loss only loses the time since the last beat. It does not emit
    usageChanged, or the grid would reorder itself under the user every minute.
*/
void ContentUsageStore::heartbeat()
{
    const qint64 now = m_clock();
    for (Session& session : m_sessions) {
        if (isGap(session.lastBeat, now)) {
            // The old row keeps its end from before the gap. Play time goes on
            // in a new one.
            if (const std::optional<qint64> rowId = insertSessionRow(session.folderName, now))
                session.rowId = *rowId;
        } else {
            updateSessionEnd(session.rowId, now);
        }
        session.lastBeat = now;
    }
}

std::optional<qint64> ContentUsageStore::insertSessionRow(const QString& folderName, const qint64 now)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("INSERT INTO sessions (folder_name, started_at, ended_at) VALUES (?, ?, ?)"));
    query.addBindValue(folderName);
    query.addBindValue(now);
    query.addBindValue(now);
    if (!execLogged(query))
        return std::nullopt;
    return query.lastInsertId().toLongLong();
}

bool ContentUsageStore::updateSessionEnd(const qint64 rowId, const qint64 now)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("UPDATE sessions SET ended_at = ? WHERE id = ?"));
    query.addBindValue(now);
    query.addBindValue(rowId);
    return execLogged(query);
}

bool ContentUsageStore::isGap(const qint64 lastBeat, const qint64 now) const
{
    return now < lastBeat || now - lastBeat > GAP_SECONDS;
}

qint64 ContentUsageStore::recentWindowStart(const qint64 now) const
{
    return now - RECENT_WINDOW_SECONDS;
}

}

#include "moc_contentusagestore.cpp"
