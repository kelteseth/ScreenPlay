// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ownworkshopcopy.h"

#include "ScreenPlayCore/projectfile.h"
#include "ScreenPlayCore/util.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QMap>

Q_LOGGING_CATEGORY(ownWorkshopCopy, "screenplay.workshop.owncopy")

namespace ScreenPlayWorkshop {

static constexpr auto s_partialSuffix = ".copying";

static QMap<QString, QFileInfo> filesIn(const QString& folder)
{
    QMap<QString, QFileInfo> files;
    if (folder.isEmpty())
        return files;
    const QDir base(folder);
    QDirIterator it(folder, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        files.insert(base.relativeFilePath(info.filePath()), info);
    }
    return files;
}

static bool sameContent(const QFileInfo& a, const QFileInfo& b)
{
    if (a.size() != b.size())
        return false;
    QFile fileA(a.filePath());
    QFile fileB(b.filePath());
    if (!fileA.open(QIODevice::ReadOnly) || !fileB.open(QIODevice::ReadOnly)) {
        qCWarning(ownWorkshopCopy) << "Could not compare" << a.filePath() << "with" << b.filePath();
        return false;
    }
    constexpr qint64 chunkSize = 1024 * 1024;
    while (!fileA.atEnd()) {
        if (fileA.read(chunkSize) != fileB.read(chunkSize))
            return false;
    }
    return true;
}

/*!
    \brief Compares the user's own copy in \a ownFolder with the Workshop download
           in \a downloadFolder, which is what Steam last delivered.

    Returns one entry per file in either folder, sorted by path, as a map with
    \c name (path relative to the folder), \c size and \c change: \c added and
    \c changed files get published by the next update, \c removed ones are only
    in the download. Reads both copies of every file with the same size, so call
    it off the GUI thread.
*/
QVariantList OwnWorkshopCopy::compareWithDownload(const QString& ownFolder, const QString& downloadFolder)
{
    const auto own = filesIn(ownFolder);
    const auto download = filesIn(downloadFolder);

    QStringList names = own.keys();
    for (const QString& name : download.keys()) {
        if (!own.contains(name))
            names.append(name);
    }
    names.sort(Qt::CaseInsensitive);

    QVariantList result;
    for (const QString& name : std::as_const(names)) {
        QString change;
        qint64 size = 0;
        if (!download.contains(name)) {
            change = "added";
            size = own.value(name).size();
        } else if (!own.contains(name)) {
            change = "removed";
            size = download.value(name).size();
        } else {
            change = sameContent(own.value(name), download.value(name)) ? "unchanged" : "changed";
            size = own.value(name).size();
        }
        result.append(QVariantMap { { "name", name }, { "size", size }, { "change", change } });
    }
    return result;
}

/*!
    \brief Returns the folder in \a contentRoot that holds the user's own copy of
           \a publishedFileID, or an empty string if there is none.
*/
QString OwnWorkshopCopy::find(const QString& contentRoot, const QVariant& publishedFileID)
{
    const quint64 id = publishedFileID.toULongLong();
    if (id == 0)
        return { };
    return findAll(contentRoot).value(id);
}

/*!
    \brief Returns the folder of every own copy in \a contentRoot, by the
           published file ID it belongs to.
*/
QHash<quint64, QString> OwnWorkshopCopy::findAll(const QString& contentRoot)
{
    QHash<quint64, QString> copies;
    if (contentRoot.isEmpty())
        return copies;

    ScreenPlay::Util util;
    const QFileInfoList folders = QDir(contentRoot).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs);
    for (const QFileInfo& folder : folders) {
        if (folder.fileName().endsWith(s_partialSuffix))
            continue;
        const QString projectPath = folder.absoluteFilePath() + "/project.json";
        if (!QFileInfo::exists(projectPath))
            continue;
        const auto project = util.openJsonFileToObject(projectPath);
        if (!project.has_value())
            continue;
        const QVariant workshopID = project->value("workshopid").toVariant();
        const quint64 id = workshopID.toULongLong();
        if (id == 0 || copies.contains(id))
            continue;
        if (ScreenPlay::ProjectFile::isSteamDownloadFolder(folder.fileName(), workshopID))
            continue;
        copies.insert(id, folder.absoluteFilePath());
    }
    return copies;
}

/*!
    \brief Returns true if the next update would publish something different
           from the Workshop download in \a downloadFolder. Stops at the first
           difference, so it reads less than compareWithDownload(). Call it off
           the GUI thread.
*/
bool OwnWorkshopCopy::hasChanges(const QString& ownFolder, const QString& downloadFolder)
{
    const auto own = filesIn(ownFolder);
    const auto download = filesIn(downloadFolder);
    if (own.size() != download.size())
        return true;
    for (auto it = own.cbegin(); it != own.cend(); ++it) {
        const auto other = download.constFind(it.key());
        if (other == download.cend() || other->size() != it->size())
            return true;
    }
    for (auto it = own.cbegin(); it != own.cend(); ++it) {
        if (!sameContent(it.value(), download.value(it.key())))
            return true;
    }
    return false;
}

/*!
    \brief Reads what a Workshop update publishes besides the files from the
           project in \a folder. The tags include the project type, which the
           Workshop filter tabs search for.
*/
std::optional<OwnWorkshopCopy::Metadata> OwnWorkshopCopy::readMetadata(const QString& folder)
{
    const auto project = ScreenPlay::Util().openJsonFileToObject(folder + "/project.json");
    if (!project.has_value()) {
        qCWarning(ownWorkshopCopy) << "Could not read the project in" << folder;
        return std::nullopt;
    }

    Metadata metadata;
    metadata.title = project->value("title").toString();
    metadata.description = project->value("description").toString();
    const QJsonArray tags = project->value("tags").toArray();
    for (const QJsonValue& tag : tags)
        metadata.tags.append(tag.toString());
    const QString type = project->value("type").toString();
    if (!type.isEmpty() && !metadata.tags.contains(type))
        metadata.tags.append(type);
    const QString preview = project->value("preview").toString();
    if (!preview.isEmpty())
        metadata.previewPath = folder + "/" + preview;
    return metadata;
}

/*!
    \brief Saves metadata changed on the Workshop page to the project in
           \a folder, so the next update doesn't publish the old values again.
           Empty values are left unchanged, as in a Workshop metadata update.
*/
bool OwnWorkshopCopy::writeMetadata(const QString& folder, const QString& title, const QString& description, const QStringList& tags)
{
    ScreenPlay::Util util;
    const QString projectPath = folder + "/project.json";
    auto project = util.openJsonFileToObject(projectPath);
    if (!project.has_value()) {
        qCWarning(ownWorkshopCopy) << "Could not read the project in" << folder;
        return false;
    }

    if (!title.isEmpty())
        project->insert("title", title);
    if (!description.isEmpty())
        project->insert("description", description);
    if (!tags.isEmpty()) {
        QStringList ownTags = tags;
        ownTags.removeAll(project->value("type").toString());
        project->insert("tags", QJsonArray::fromStringList(ownTags));
    }

    if (!util.writeJsonObjectToFile(projectPath, *project)) {
        qCWarning(ownWorkshopCopy) << "Could not write the project in" << folder;
        return false;
    }
    return true;
}

/*!
    \brief Copies \a downloadFolder into \a contentRoot as the user's own copy of
           \a publishedFileID and returns the new folder. The Workshop page is
           the current truth, so \a title, \a description and \a tags replace
           what the download has. Older uploads have no \c workshopid in their
           download, so it is always written. Blocking: run it on a worker thread.
*/
std::optional<QString> OwnWorkshopCopy::create(const QString& downloadFolder, const QString& contentRoot, const QVariant& publishedFileID,
    const QString& title, const QString& description, const QStringList& tags)
{
    if (contentRoot.isEmpty() || !QDir().mkpath(contentRoot)) {
        qCWarning(ownWorkshopCopy) << "Could not create the content folder:" << contentRoot;
        return std::nullopt;
    }

    const QFileInfoList leftovers = QDir(contentRoot).entryInfoList({ QString("*") + s_partialSuffix }, QDir::NoDotAndDotDot | QDir::AllDirs);
    for (const QFileInfo& leftover : leftovers)
        QDir(leftover.absoluteFilePath()).removeRecursively();

    // Same name format as Create, which isSteamDownloadFolder relies on.
    const QString target = contentRoot + "/" + QDateTime::currentDateTime().toString("ddMMyyyyhhmmss");
    if (QFileInfo::exists(target)) {
        qCWarning(ownWorkshopCopy) << "Target folder already exists:" << target;
        return std::nullopt;
    }

    // Only the final rename makes the item appear in the Installed list.
    const QString partial = target + s_partialSuffix;
    const auto fail = [&partial](const char* reason) -> std::optional<QString> {
        qCWarning(ownWorkshopCopy) << reason << partial;
        QDir(partial).removeRecursively();
        return std::nullopt;
    };

    ScreenPlay::Util util;
    if (!util.copyRecursively(downloadFolder, partial))
        return fail("Could not copy the download to");

    const QString projectPath = partial + "/project.json";
    auto project = util.openJsonFileToObject(projectPath);
    if (!project.has_value())
        return fail("No valid project in");
    project->insert("workshopid", QString::number(publishedFileID.toULongLong()));
    if (!util.writeJsonObjectToFile(projectPath, *project))
        return fail("Could not write the project in");
    if (!writeMetadata(partial, title, description, tags))
        return fail("Could not write the metadata in");

    if (!QDir().rename(partial, target))
        return fail("Could not rename");
    return target;
}

} // namespace ScreenPlayWorkshop
