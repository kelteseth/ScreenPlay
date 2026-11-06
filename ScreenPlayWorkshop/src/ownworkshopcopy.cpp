// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ownworkshopcopy.h"

#include "ScreenPlayCore/projectfile.h"
#include "ScreenPlayCore/util.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>

Q_LOGGING_CATEGORY(ownWorkshopCopy, "screenplay.workshop.owncopy")

namespace ScreenPlayWorkshop {

static constexpr auto s_partialSuffix = ".copying";

/*!
    \brief Returns the folder in \a contentRoot that holds the user's own copy of
           \a publishedFileID, or an empty string if there is none.
*/
QString OwnWorkshopCopy::find(const QString& contentRoot, const QVariant& publishedFileID)
{
    const quint64 id = publishedFileID.toULongLong();
    if (id == 0 || contentRoot.isEmpty())
        return { };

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
        if (workshopID.toULongLong() != id)
            continue;
        if (ScreenPlay::ProjectFile::isSteamDownloadFolder(folder.fileName(), workshopID))
            continue;
        return folder.absoluteFilePath();
    }
    return { };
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
