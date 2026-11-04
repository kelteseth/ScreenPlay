// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlay/installedcontentmigrator.h"
#include "ScreenPlayCore/projectfile.h"
#include "ScreenPlayCore/util.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QPromise>
#include <QSaveFile>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(installedContentMigrator, "screenplay.installedcontentmigrator")

namespace ScreenPlay {

static constexpr auto s_partialSuffix = ".moving";
static constexpr int s_progressRange = 1000;
static constexpr qint64 s_copyChunkSize = 4 * 1024 * 1024;

InstalledContentMigrator::InstalledContentMigrator(QObject* parent)
    : QObject(parent)
{
    QObject::connect(&m_watcher, &QFutureWatcher<Result>::progressValueChanged, this, [this](int value) {
        m_progress = static_cast<qreal>(value) / s_progressRange;
        emit progressChanged(m_progress);
    });
    QObject::connect(&m_watcher, &QFutureWatcher<Result>::progressTextChanged, this, [this](const QString& text) {
        m_currentItem = text;
        emit currentItemChanged(m_currentItem);
    });
    QObject::connect(&m_watcher, &QFutureWatcher<Result>::finished, this, [this]() {
        const Result result = m_watcher.future().isResultReadyAt(0) ? m_watcher.result() : Result { };
        m_running = false;
        emit runningChanged(m_running);
        emit finished(result.moved, result.failed);
    });
}

InstalledContentMigrator::~InstalledContentMigrator()
{
    m_watcher.disconnect(this);
    m_watcher.cancel();
    m_watcher.waitForFinished();
}

void InstalledContentMigrator::start(const QString& workshopPath, const QString& userPath, const QString& profilesFile)
{
    if (m_running) {
        qCWarning(installedContentMigrator) << "Already running";
        return;
    }
    m_running = true;
    emit runningChanged(m_running);
    m_watcher.setFuture(QtConcurrent::run(&InstalledContentMigrator::run, workshopPath, userPath, profilesFile));
}

static qint64 folderSize(const QString& path)
{
    qint64 size = 0;
    QDirIterator it(path, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext())
        size += it.nextFileInfo().size();
    return size;
}

static bool copyFile(const QString& source, const QString& target, const InstalledContentMigrator::CopyProgress& onCopied)
{
    QFile in(source);
    QFile out(target);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly)) {
        qCWarning(installedContentMigrator) << "Could not copy:" << source << in.errorString() << "to" << target << out.errorString();
        return false;
    }
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(s_copyChunkSize);
        if (chunk.isEmpty() || out.write(chunk) != chunk.size()) {
            qCWarning(installedContentMigrator) << "Could not copy:" << source << in.errorString() << "to" << target << out.errorString();
            return false;
        }
        if (onCopied && !onCopied(chunk.size()))
            return false;
    }
    return true;
}

static bool copyFolder(const QString& source, const QString& target, const InstalledContentMigrator::CopyProgress& onCopied)
{
    if (!QDir().mkpath(target)) {
        qCWarning(installedContentMigrator) << "Could not create folder:" << target;
        return false;
    }
    const QDir sourceDir(source);
    QDirIterator it(source, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        const QString destination = target + "/" + sourceDir.relativeFilePath(info.absoluteFilePath());
        if (info.isDir()) {
            if (!QDir().mkpath(destination)) {
                qCWarning(installedContentMigrator) << "Could not create folder:" << destination;
                return false;
            }
        } else if (!QDir().mkpath(QFileInfo(destination).path()) || !copyFile(info.absoluteFilePath(), destination, onCopied)) {
            return false;
        }
    }
    return true;
}

/*!
    \brief Copies \a source to \a target, then removes \a source. For moves
    between drives, where a rename is not possible. The copy gets its final
    name only when complete, so a crash leaves \a source intact and never a
    half copied item in the library.
*/
bool InstalledContentMigrator::copyThenRemoveFolder(const QString& source, const QString& target, const CopyProgress& onCopied)
{
    const QString partial = target + s_partialSuffix;
    QDir(partial).removeRecursively();
    if (!copyFolder(source, partial, onCopied)) {
        QDir(partial).removeRecursively();
        return false;
    }
    if (!QDir().rename(partial, target)) {
        qCWarning(installedContentMigrator) << "Could not rename:" << partial << "to" << target;
        QDir(partial).removeRecursively();
        return false;
    }
    if (!QDir(source).removeRecursively())
        qCWarning(installedContentMigrator) << "Moved, but could not remove the old folder:" << source;
    return true;
}

void InstalledContentMigrator::run(QPromise<Result>& promise, const QString& workshopPath, const QString& userPath, const QString& profilesFile)
{
    Result result;
    promise.setProgressRange(0, s_progressRange);
    if (!QDir().mkpath(userPath)) {
        qCWarning(installedContentMigrator) << "Could not create user content folder:" << userPath;
        promise.addResult(result);
        return;
    }

    const QFileInfoList userFolders = QDir(userPath).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs);
    for (const QFileInfo& folder : userFolders) {
        if (folder.fileName().endsWith(s_partialSuffix))
            QDir(folder.absoluteFilePath()).removeRecursively();
    }

    QFileInfoList ownItems;
    qint64 totalBytes = 0;
    const QFileInfoList folders = QDir(workshopPath).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs);
    for (const QFileInfo& folder : folders) {
        const auto project = Util().openJsonFileToObject(folder.absoluteFilePath() + "/project.json");
        if (!project.has_value())
            continue;
        if (ProjectFile::isSteamDownloadFolder(folder.fileName(), project->value("workshopid").toVariant()))
            continue;
        ownItems.append(folder);
        totalBytes += folderSize(folder.absoluteFilePath());
    }

    qint64 doneBytes = 0;
    const auto reportProgress = [&](const QString& item) {
        const int value = totalBytes > 0 ? static_cast<int>(doneBytes * s_progressRange / totalBytes) : 0;
        promise.setProgressValueAndText(value, item);
    };

    for (const QFileInfo& folder : std::as_const(ownItems)) {
        if (promise.isCanceled())
            break;

        const QString source = folder.absoluteFilePath();
        const QString item = folder.fileName();
        const QString target = userPath + "/" + item;
        const qint64 itemBytes = folderSize(source);
        const qint64 bytesBeforeItem = doneBytes;
        reportProgress(item);

        const auto onCopied = [&](qint64 bytes) {
            doneBytes += bytes;
            reportProgress(item);
            return !promise.isCanceled();
        };
        if (QFileInfo::exists(target)) {
            qCWarning(installedContentMigrator) << "Not moving, target already exists:" << target;
            ++result.failed;
        } else if (QDir().rename(source, target) || copyThenRemoveFolder(source, target, onCopied)) {
            ++result.moved;
        } else {
            qCWarning(installedContentMigrator) << "Could not move:" << source << "to" << target;
            ++result.failed;
        }
        doneBytes = bytesBeforeItem + itemBytes;
        reportProgress(item);
    }

    rewriteProfilePaths(profilesFile, workshopPath, userPath);
    qCInfo(installedContentMigrator) << "Moved" << result.moved << "items to" << userPath << "," << result.failed << "failed";
    promise.addResult(result);
}

static QJsonValue rewritePaths(const QJsonValue& value, const QString& workshopPath, const QString& userPath, bool& changed)
{
    if (value.isObject()) {
        QJsonObject object = value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it)
            it.value() = rewritePaths(it.value(), workshopPath, userPath, changed);
        return object;
    }
    if (value.isArray()) {
        QJsonArray array = value.toArray();
        for (auto entry : array)
            entry = rewritePaths(entry, workshopPath, userPath, changed);
        return array;
    }
    if (!value.isString())
        return value;

    const QString path = QDir::fromNativeSeparators(value.toString());
    const QString prefix = workshopPath + "/";
    if (!path.startsWith(prefix, Qt::CaseInsensitive))
        return value;
    const QString relative = path.mid(prefix.size());
    const QString folder = relative.section('/', 0, 0);
    // Checked on disk rather than from a list of moved folders, so that a
    // restart after a crash between the move and this rewrite still fixes it.
    if (QFileInfo::exists(workshopPath + "/" + folder) || !QFileInfo::exists(userPath + "/" + folder))
        return value;
    changed = true;
    return userPath + "/" + relative;
}

/*!
    \brief Timelines and widgets are saved with absolute paths, which point
    into the old folder after a move. Returns \c false only if the file could
    not be read or written.
*/
bool InstalledContentMigrator::rewriteProfilePaths(const QString& profilesFile, const QString& workshopPath, const QString& userPath)
{
    if (!QFileInfo::exists(profilesFile))
        return true;
    const auto profiles = Util().openJsonFileToObject(profilesFile);
    if (!profiles.has_value()) {
        qCWarning(installedContentMigrator) << "Could not read:" << profilesFile;
        return false;
    }

    bool changed = false;
    const QJsonValue rewritten = rewritePaths(*profiles, QDir::cleanPath(workshopPath), QDir::cleanPath(userPath), changed);
    if (!changed)
        return true;

    QSaveFile file(profilesFile);
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(installedContentMigrator) << "Could not write:" << profilesFile << file.errorString();
        return false;
    }
    file.write(QJsonDocument(rewritten.toObject()).toJson());
    if (!file.commit()) {
        qCWarning(installedContentMigrator) << "Could not write:" << profilesFile << file.errorString();
        return false;
    }
    return true;
}

}

#include "moc_installedcontentmigrator.cpp"
