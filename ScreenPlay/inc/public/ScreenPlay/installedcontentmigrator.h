// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <functional>

template <typename T>
class QPromise;

namespace ScreenPlay {

/*!
    \class ScreenPlay::InstalledContentMigrator
    \brief Moves the user's own items out of the Steam Workshop folder, where
    Steam builds used to save them, and updates \c profiles.json to match.

    Runs once on a worker thread and reports its progress to QML. Steam's own
    downloads stay. An item that fails stays where it is and keeps working from
    there. Stopping half way is safe: starting again picks up the remaining items.
*/
class InstalledContentMigrator : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    Q_PROPERTY(bool running READ running NOTIFY runningChanged FINAL)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged FINAL)
    Q_PROPERTY(QString currentItem READ currentItem NOTIFY currentItemChanged FINAL)

public:
    struct Result {
        int moved = 0;
        int failed = 0;
    };
    // Receives the bytes just copied. Returning false stops the copy.
    using CopyProgress = std::function<bool(qint64)>;

    explicit InstalledContentMigrator(QObject* parent = nullptr);
    ~InstalledContentMigrator() override;

    void start(const QString& workshopPath, const QString& userPath, const QString& profilesFile);

    bool running() const { return m_running; }
    qreal progress() const { return m_progress; }
    const QString& currentItem() const { return m_currentItem; }

    [[nodiscard]] static bool copyThenRemoveFolder(const QString& source, const QString& target, const CopyProgress& onCopied = { });

signals:
    void runningChanged(bool running);
    void progressChanged(qreal progress);
    void currentItemChanged(const QString& currentItem);
    void finished(int moved, int failed);

private:
    static void run(QPromise<Result>& promise, const QString& workshopPath, const QString& userPath, const QString& profilesFile);
    static bool rewriteProfilePaths(const QString& profilesFile, const QString& workshopPath, const QString& userPath);

    QFutureWatcher<Result> m_watcher;
    bool m_running = false;
    qreal m_progress = 0;
    QString m_currentItem;
};

}
