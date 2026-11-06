// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "steamworkshopitemops.h"
#include "ownworkshopcopy.h"
#include "steamworkshop.h"

#include <QFileInfo>
#include <QLoggingCategory>
#include <QtConcurrent/QtConcurrent>

Q_LOGGING_CATEGORY(workshopItemOps, "screenplay.workshop.itemops")

namespace ScreenPlayWorkshop {

/*!
    \class ScreenPlayWorkshop::SteamWorkshopItemOps
    \inmodule ScreenPlayWorkshop
    \brief Handles single-item operations: details, metadata/content update,
           delete, vote, subscribe/unsubscribe, install info and file listing.

    Exposed to QML via \c SteamWorkshop::itemOps.
*/

/*!
    \fn SteamWorkshopItemOps::SteamWorkshopItemOps(SteamWorkshop &workshop, quint64 appID)
    \brief Constructs a SteamWorkshopItemOps that operates on behalf of \a workshop
           using the Steam App ID \a appID.
*/
SteamWorkshopItemOps::SteamWorkshopItemOps(SteamWorkshop& workshop, quint64 appID)
    : m_workshop(workshop)
    , m_appID(appID)
{
    QObject::connect(&m_fileChangesWatcher, &QFutureWatcher<QVariantList>::finished, this, [this]() {
        emit fileChangesReady(m_fileChangesFileID, m_fileChangesWatcher.result());
    });
    QObject::connect(&m_unpublishedChangesWatcher, &QFutureWatcher<QStringList>::finished, this, [this]() {
        emit unpublishedChangesReady(m_unpublishedChangesWatcher.result());
    });
}

/*!
    \fn void SteamWorkshopItemOps::requestWorkshopItemDetails(const QVariant publishedFileID)
    \brief Fetches the abbreviated details (title, tags, description, votes, owner)
           for the item identified by \a publishedFileID. Emits
           \c requestItemDetailReturned and triggers a creator name lookup when
           the Steam callback returns.
*/
void SteamWorkshopItemOps::requestWorkshopItemDetails(const QVariant publishedFileID)
{
    SteamWorkshop::QueryGuard guard(m_workshop);
    if (!guard)
        return;

    if (!m_workshop.checkOnline())
        return;

    if (!SteamUGC()) {
        qCWarning(workshopItemOps) << "SteamUGC() is null in requestWorkshopItemDetails";
        return;
    }

    auto id = publishedFileID.toULongLong();
    auto apiCall = UGCQueryBuilder::details(&id, 1).send();

    guard.dismiss();
    SteamAsyncCall<SteamUGCQueryCompleted_t>::create(apiCall, [this](SteamUGCQueryCompleted_t* pCallback, bool bIOFailure) {
        m_workshop.setQueryActive(false);
        if (bIOFailure) {
            qCWarning(workshopItemOps) << "requestWorkshopItemDetails IO failure";
            return;
        }

        SteamUGCDetails_t details;
        for (uint32 i = 0; i < pCallback->m_unTotalMatchingResults; ++i) {
            if (SteamUGC()->GetQueryUGCResult(pCallback->m_handle, i, &details)) {
                WorkshopItemDetail detail;
                detail.title = QString::fromUtf8(details.m_rgchTitle);
                detail.tags = QString::fromUtf8(details.m_rgchTags).split(",", Qt::SkipEmptyParts);
                detail.steamIDOwner = details.m_ulSteamIDOwner;
                detail.description = QString::fromUtf8(details.m_rgchDescription);
                detail.votesUp = details.m_unVotesUp;
                detail.votesDown = details.m_unVotesDown;
                detail.url = QString::fromUtf8(details.m_rgchURL);
                detail.fileSize = QVariant::fromValue<int32>(details.m_nFileSize);
                detail.publishedFileId = QVariant::fromValue<uint64>(details.m_nPublishedFileId);
                emit requestItemDetailReturned(detail);
                m_workshop.requestCreatorName(QString::number(details.m_ulSteamIDOwner));
            } else {
                qCWarning(workshopItemOps) << "GetQueryUGCResult failed!";
            }
        }
        SteamUGC()->ReleaseQueryUGCRequest(pCallback->m_handle); }, this);
}

/*!
    \fn void SteamWorkshopItemOps::requestProfileItemDetails(const QVariant publishedFileID)
    \brief Fetches the full details (including statistics, children, preview URL
           and visibility) for the item identified by \a publishedFileID.
           Emits \c requestProfileItemDetailReturned when done.
*/
void SteamWorkshopItemOps::requestProfileItemDetails(const QVariant publishedFileID)
{
    SteamWorkshop::QueryGuard guard(m_workshop);
    if (!guard)
        return;

    if (!m_workshop.checkOnline())
        return;

    auto id = publishedFileID.toULongLong();
    auto apiCall = UGCQueryBuilder::details(&id, 1)
                       .withLongDescription()
                       .withKeyValueTags()
                       .withChildren()
                       .send();

    guard.dismiss();
    SteamAsyncCall<SteamUGCQueryCompleted_t>::create(apiCall, [this](SteamUGCQueryCompleted_t* pCallback, bool bIOFailure) {
        m_workshop.setQueryActive(false);
        if (bIOFailure) {
            qCWarning(workshopItemOps) << "requestProfileItemDetails IO failure";
            return;
        }

        SteamUGCDetails_t details;
        for (uint32 i = 0; i < pCallback->m_unTotalMatchingResults; ++i) {
            if (SteamUGC()->GetQueryUGCResult(pCallback->m_handle, i, &details)) {
                std::array<char, 512> previewUrl {};
                SteamUGC()->GetQueryUGCPreviewURL(pCallback->m_handle, i, previewUrl.data(), 512);

                quint64 subscriptionCount = 0;
                quint64 favoriteCount = 0;
                quint64 followerCount = 0;
                quint64 uniqueWebsiteViews = 0;
                SteamUGC()->GetQueryUGCStatistic(pCallback->m_handle, i, EItemStatistic::k_EItemStatistic_NumSubscriptions, &subscriptionCount);
                SteamUGC()->GetQueryUGCStatistic(pCallback->m_handle, i, EItemStatistic::k_EItemStatistic_NumFavorites, &favoriteCount);
                SteamUGC()->GetQueryUGCStatistic(pCallback->m_handle, i, EItemStatistic::k_EItemStatistic_NumFollowers, &followerCount);
                SteamUGC()->GetQueryUGCStatistic(pCallback->m_handle, i, EItemStatistic::k_EItemStatistic_NumUniqueWebsiteViews, &uniqueWebsiteViews);

                WorkshopProfileItemDetail detail;
                detail.publishedFileId = QVariant::fromValue<uint64>(details.m_nPublishedFileId);
                detail.title = QString::fromUtf8(details.m_rgchTitle);
                detail.description = QString::fromUtf8(details.m_rgchDescription);
                detail.tags = QString::fromUtf8(details.m_rgchTags).split(",", Qt::SkipEmptyParts);
                detail.steamIDOwner = details.m_ulSteamIDOwner;
                detail.votesUp = details.m_unVotesUp;
                detail.votesDown = details.m_unVotesDown;
                detail.score = details.m_flScore;
                detail.url = QString::fromUtf8(details.m_rgchURL);
                detail.fileSize = QVariant::fromValue<int32>(details.m_nFileSize);
                detail.totalFileSize = QVariant::fromValue<uint64>(details.m_ulTotalFilesSize);
                detail.previewUrl = QString::fromUtf8(previewUrl.data());
                detail.timeCreated = details.m_rtimeCreated;
                detail.timeUpdated = details.m_rtimeUpdated;
                detail.visibility = static_cast<int>(details.m_eVisibility);
                detail.banned = details.m_bBanned;
                detail.acceptedForUse = details.m_bAcceptedForUse;
                detail.subscriptionCount = subscriptionCount;
                detail.favoriteCount = favoriteCount;
                detail.followerCount = followerCount;
                detail.uniqueWebsiteViews = uniqueWebsiteViews;
                detail.numChildren = details.m_unNumChildren;
                emit requestProfileItemDetailReturned(detail);
            } else {
                qCWarning(workshopItemOps) << "GetQueryUGCResult failed for profile item!";
            }
        }
        SteamUGC()->ReleaseQueryUGCRequest(pCallback->m_handle); }, this);
}

/*!
    \fn void SteamWorkshopItemOps::updateItemMetadata(const QVariant publishedFileID, const QString &title, const QString &description, const QStringList &tags, int visibility)
    \brief Submits a metadata update for \a publishedFileID. Only non-empty
           values overwrite the existing field; pass \c{visibility < 0} to leave
           visibility unchanged. Emits \c workshopItemMetadataUpdated when done.
*/
void SteamWorkshopItemOps::updateItemMetadata(const QVariant publishedFileID, const QString& title, const QString& description, const QStringList& tags, const int visibility)
{
    if (!m_workshop.checkOnline())
        return;

    const auto fileId = publishedFileID.toULongLong();
    qCInfo(workshopItemOps) << "updateItemMetadata: fileId=" << fileId
                            << "title=" << title
                            << "tags=" << tags
                            << "visibility=" << visibility;

    auto updateHandle = SteamUGC()->StartItemUpdate(m_appID, fileId);

    if (!title.isEmpty())
        SteamUGC()->SetItemTitle(updateHandle, title.toUtf8().constData());

    if (!description.isEmpty())
        SteamUGC()->SetItemDescription(updateHandle, description.toUtf8().constData());

    SteamTagArray tagArray(tags);
    if (!tagArray.isEmpty()) {
        qCInfo(workshopItemOps) << "updateItemMetadata: setting" << tagArray.count() << "tags";
        SteamUGC()->SetItemTags(updateHandle, tagArray.get());
    }

    if (visibility >= 0)
        SteamUGC()->SetItemVisibility(updateHandle, static_cast<ERemoteStoragePublishedFileVisibility>(visibility));

    auto apiCall = SteamUGC()->SubmitItemUpdate(updateHandle, nullptr);
    if (apiCall == k_uAPICallInvalid) {
        qCWarning(workshopItemOps) << "updateItemMetadata: SubmitItemUpdate returned invalid API call!";
        emit workshopItemMetadataUpdated(false, QVariant::fromValue<quint64>(fileId), 0);
        return;
    }

    SteamAsyncCall<SubmitItemUpdateResult_t>::create(apiCall, [this, fileId, title, description, tags](SubmitItemUpdateResult_t* pCallback, bool bIOFailure) {
        if (bIOFailure) {
            qCWarning(workshopItemOps) << "updateItemMetadata IO Failure";
            emit workshopItemMetadataUpdated(false, QVariant::fromValue<quint64>(fileId), 0);
            return;
        }

        const bool success = (pCallback->m_eResult == k_EResultOK);
        if (success) {
            qCInfo(workshopItemOps) << "Successfully updated item metadata:" << pCallback->m_nPublishedFileId;
            const QString ownCopy = ownCopyPath(QVariant::fromValue<quint64>(fileId));
            if (!ownCopy.isEmpty())
                OwnWorkshopCopy::writeMetadata(ownCopy, title, description, tags);
        } else {
            qCWarning(workshopItemOps) << "Failed to update item metadata:" << pCallback->m_nPublishedFileId
                       << "EResult:" << pCallback->m_eResult
                       << "NeedsWorkshopAgreement:" << pCallback->m_bUserNeedsToAcceptWorkshopLegalAgreement;
        }
        emit workshopItemMetadataUpdated(success, QVariant::fromValue<quint64>(pCallback->m_nPublishedFileId), static_cast<int>(pCallback->m_eResult)); }, this);
}

/*!
    \fn QVariantMap SteamWorkshopItemOps::getItemInstallInfo(const QVariant publishedFileID) const
    \brief Returns a map with \c{"path"} (QString), \c{"sizeOnDisk"} (quint64)
           and \c{"timestamp"} (uint32) for the installed item identified by
           \a publishedFileID, or an empty map if the item is not installed.
*/
QVariantMap SteamWorkshopItemOps::getItemInstallInfo(const QVariant publishedFileID) const
{
    QVariantMap result;
    if (!SteamUGC())
        return result;

    const auto id = publishedFileID.toULongLong();
    uint64 punSizeOnDisk = 0;
    std::array<char, 4096> pchFolder { };
    uint32 punTimeStamp = 0;

    if (!SteamUGC()->GetItemInstallInfo(id, &punSizeOnDisk, pchFolder.data(), pchFolder.size(), &punTimeStamp)) {
        return result;
    }

    result["path"] = QString::fromUtf8(pchFolder.data());
    result["sizeOnDisk"] = QVariant::fromValue<quint64>(punSizeOnDisk);
    result["timestamp"] = punTimeStamp;
    return result;
}

/*!
    \brief Returns a list of maps (\c{"name"}, \c{"size"}) for every file found
           recursively under \a path.
*/
QVariantList SteamWorkshopItemOps::getFolderFileList(const QString& path) const
{
    QVariantList files;
    if (path.isEmpty())
        return files;

    QDirIterator it(path, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);

    const QDir baseDir(path);
    while (it.hasNext()) {
        it.next();
        QVariantMap entry;
        entry["name"] = baseDir.relativeFilePath(it.filePath());
        entry["size"] = it.fileInfo().size();
        files.append(entry);
    }

    return files;
}

/*!
    \brief Compares the own copy in \a ownFolder with the Workshop download in
           \a downloadFolder of \a publishedFileID on a worker thread, and emits
           \c fileChangesReady with the result. A new request replaces a running one.
    \sa OwnWorkshopCopy::compareWithDownload()
*/
void SteamWorkshopItemOps::requestFileChanges(const QVariant publishedFileID, const QString& ownFolder, const QString& downloadFolder)
{
    // setFuture() lets go of a running comparison, so its stale result is never emitted.
    m_fileChangesFileID = publishedFileID;
    m_fileChangesWatcher.setFuture(QtConcurrent::run([ownFolder, downloadFolder]() {
        return OwnWorkshopCopy::compareWithDownload(ownFolder, downloadFolder);
    }));
}

/*!
    \brief Checks which of \a publishedFileIDs have an own copy that differs
           from their Workshop download, on a worker thread. Emits
           \c unpublishedChangesReady with their IDs as strings. Items without
           an own copy or a download are left out. A new request replaces a
           running one.
*/
void SteamWorkshopItemOps::requestUnpublishedChanges(const QVariantList& publishedFileIDs)
{
    // Steam is only called from the GUI thread, so the download folders are looked up here.
    QHash<quint64, QString> downloads;
    for (const QVariant& publishedFileID : publishedFileIDs) {
        const QString path = getItemInstallInfo(publishedFileID).value("path").toString();
        if (!path.isEmpty())
            downloads.insert(publishedFileID.toULongLong(), path);
    }
    m_unpublishedChangesWatcher.setFuture(QtConcurrent::run([downloads, contentRoot = m_contentRoot]() {
        const QHash<quint64, QString> ownCopies = OwnWorkshopCopy::findAll(contentRoot);
        QStringList changed;
        for (auto it = downloads.cbegin(); it != downloads.cend(); ++it) {
            const QString ownCopy = ownCopies.value(it.key());
            if (!ownCopy.isEmpty() && OwnWorkshopCopy::hasChanges(ownCopy, it.value()))
                changed.append(QString::number(it.key()));
        }
        return changed;
    }));
}

/*!
    \brief Returns the preview image of the own copy in \a ownFolder as a file
           URL, or an empty URL if it has none.
*/
QUrl SteamWorkshopItemOps::ownCopyPreviewUrl(const QString& ownFolder) const
{
    const auto metadata = OwnWorkshopCopy::readMetadata(ownFolder);
    if (!metadata.has_value() || metadata->previewPath.isEmpty())
        return { };
    const QFileInfo preview(metadata->previewPath);
    if (!preview.exists())
        return { };
    QUrl url = QUrl::fromLocalFile(preview.absoluteFilePath());
    // An edited preview keeps its path, and the QML image cache is keyed by URL.
    url.setQuery("modified=" + QString::number(preview.lastModified().toMSecsSinceEpoch()));
    return url;
}

/*!
    \brief Returns the user's own, editable copy of \a publishedFileID, or an
           empty string if there is none on this PC.
*/
QString SteamWorkshopItemOps::ownCopyPath(const QVariant publishedFileID) const
{
    return OwnWorkshopCopy::find(m_contentRoot, publishedFileID);
}

/*!
    \brief Copies the Workshop download of \a publishedFileID into the user's own
           content folder, with the \a title, \a description and \a tags the
           Workshop page has now. Emits \c ownCopyCreated when done.
*/
void SteamWorkshopItemOps::createOwnCopy(const QVariant publishedFileID, const QString& title, const QString& description, const QStringList& tags)
{
    if (m_ownCopyWatcher.isRunning()) {
        qCWarning(workshopItemOps) << "Already creating an own copy, ignoring" << publishedFileID;
        return;
    }

    const QString downloadFolder = getItemInstallInfo(publishedFileID).value("path").toString();
    if (downloadFolder.isEmpty()) {
        qCWarning(workshopItemOps) << "Item is not installed:" << publishedFileID;
        emit ownCopyCreated(false, publishedFileID);
        return;
    }

    QObject::connect(&m_ownCopyWatcher, &QFutureWatcher<std::optional<QString>>::finished, this, [this, publishedFileID]() { emit ownCopyCreated(m_ownCopyWatcher.result().has_value(), publishedFileID); }, Qt::SingleShotConnection);
    m_ownCopyWatcher.setFuture(QtConcurrent::run([downloadFolder, contentRoot = m_contentRoot, publishedFileID, title, description, tags]() {
        return OwnWorkshopCopy::create(downloadFolder, contentRoot, publishedFileID, title, description, tags);
    }));
}

/*!
    \brief Publishes the user's own copy of \a publishedFileID: its files, title,
           description, tags and preview image, with the optional \a changeNote.
           Never uploads the Workshop download, which can be older than what is
           published. Progress can be polled via getContentUpdateProgress(). Emits
           \c workshopItemContentUpdated when the Steam callback returns.
*/
void SteamWorkshopItemOps::updateItemContent(const QVariant publishedFileID, const QString& changeNote)
{
    const auto fileId = publishedFileID.toULongLong();
    const auto fail = [this, fileId](const char* reason) {
        qCWarning(workshopItemOps) << "updateItemContent:" << reason << fileId;
        m_contentUpdateHandle = k_UGCUpdateHandleInvalid;
        emit workshopItemContentUpdated(false, QVariant::fromValue<quint64>(fileId), k_EResultFail);
    };

    if (!m_workshop.checkOnline())
        return fail("Steam is offline");

    const QString folder = ownCopyPath(publishedFileID);
    if (folder.isEmpty())
        return fail("No own copy of");

    const auto metadata = OwnWorkshopCopy::readMetadata(folder);
    if (!metadata.has_value())
        return fail("No valid project in the own copy of");

    m_contentUpdateHandle = SteamUGC()->StartItemUpdate(m_appID, fileId);
    if (m_contentUpdateHandle == k_UGCUpdateHandleInvalid)
        return fail("StartItemUpdate failed for");

    if (!SteamUGC()->SetItemContent(m_contentUpdateHandle, folder.toUtf8().constData()))
        return fail("SetItemContent failed for");

    if (!metadata->title.isEmpty())
        SteamUGC()->SetItemTitle(m_contentUpdateHandle, metadata->title.toUtf8().constData());
    if (!metadata->description.isEmpty())
        SteamUGC()->SetItemDescription(m_contentUpdateHandle, metadata->description.toUtf8().constData());
    SteamTagArray tagArray(metadata->tags);
    if (!tagArray.isEmpty())
        SteamUGC()->SetItemTags(m_contentUpdateHandle, tagArray.get());

    // Steam rejects the whole update if the preview is over its 1 MB limit.
    const QFileInfo preview(metadata->previewPath);
    if (preview.isFile() && preview.size() <= 1000 * 1000)
        SteamUGC()->SetItemPreview(m_contentUpdateHandle, metadata->previewPath.toUtf8().constData());
    else if (!metadata->previewPath.isEmpty())
        qCWarning(workshopItemOps) << "Keeping the published preview, this one is missing or over 1 MB:" << metadata->previewPath;

    const auto apiCall = SteamUGC()->SubmitItemUpdate(
        m_contentUpdateHandle,
        changeNote.isEmpty() ? nullptr : changeNote.toUtf8().constData());
    if (apiCall == k_uAPICallInvalid)
        return fail("SubmitItemUpdate failed for");

    SteamAsyncCall<SubmitItemUpdateResult_t>::create(apiCall, [this, fileId](SubmitItemUpdateResult_t* pCallback, bool bIOFailure) {
        m_contentUpdateHandle = k_UGCUpdateHandleInvalid;

        if (bIOFailure) {
            qCWarning(workshopItemOps) << "updateItemContent IO Failure";
            emit workshopItemContentUpdated(false, QVariant::fromValue<quint64>(fileId), k_EResultIOFailure);
            return;
        }

        const bool success = (pCallback->m_eResult == k_EResultOK);
        if (success) {
            qCInfo(workshopItemOps) << "Successfully updated item content:" << pCallback->m_nPublishedFileId;
            // Steam otherwise fetches the new version whenever it likes, and until then
            // the download, and with it the file comparison, shows the old content.
            if (SteamUGC()->GetItemState(fileId) & k_EItemStateInstalled)
                SteamUGC()->DownloadItem(fileId, true);
        } else {
            qCWarning(workshopItemOps) << "Failed to update item content:" << pCallback->m_nPublishedFileId
                       << "Result:" << pCallback->m_eResult;
        }
        emit workshopItemContentUpdated(success, QVariant::fromValue<quint64>(pCallback->m_nPublishedFileId), static_cast<int>(pCallback->m_eResult)); }, this);
}

/*!
    \fn QVariantMap SteamWorkshopItemOps::getContentUpdateProgress() const
    \brief Returns a map with \c{"progress"} (double 0–1), \c{"status"} (int),
           \c{"bytesProcessed"} and \c{"bytesTotal"} for the in-progress content
           upload. Returns \c{progress=0} and \c{status=0} when no upload is active.
*/
QVariantMap SteamWorkshopItemOps::getContentUpdateProgress() const
{
    QVariantMap result;
    if (m_contentUpdateHandle == k_UGCUpdateHandleInvalid) {
        result["progress"] = 0.0;
        result["status"] = 0;
        return result;
    }

    uint64 bytesProcessed = 0;
    uint64 bytesTotal = 0;
    const auto status = SteamUGC()->GetItemUpdateProgress(m_contentUpdateHandle, &bytesProcessed, &bytesTotal);

    auto progress = 0.0;
    if (bytesTotal > 0) {
        progress = static_cast<double>(bytesProcessed) / static_cast<double>(bytesTotal);
    }

    result["progress"] = progress;
    result["status"] = static_cast<int>(status);
    result["bytesProcessed"] = QVariant::fromValue<quint64>(bytesProcessed);
    result["bytesTotal"] = QVariant::fromValue<quint64>(bytesTotal);
    return result;
}

/*!
    \fn void SteamWorkshopItemOps::deleteItem(const QVariant publishedFileID)
    \brief Permanently deletes the Workshop item identified by \a publishedFileID
           from Steam. Emits \c workshopItemDeleted when the Steam callback
           returns. The workshop wires this signal to remove the item from the
           profile list model.
*/
void SteamWorkshopItemOps::deleteItem(const QVariant publishedFileID)
{
    if (!m_workshop.checkOnline())
        return;

    const auto fileId = publishedFileID.toULongLong();
    qCInfo(workshopItemOps) << "Deleting workshop item:" << fileId;

    SteamAsyncCall<DeleteItemResult_t>::create(SteamUGC()->DeleteItem(fileId), [this, fileId](DeleteItemResult_t* pCallback, bool bIOFailure) {
            if (bIOFailure) {
                qCWarning(workshopItemOps) << "deleteItem IO Failure";
                emit workshopItemDeleted(false, QVariant::fromValue<quint64>(fileId));
                return;
            }

            const bool success = (pCallback->m_eResult == k_EResultOK);
            if (success) {
                qCInfo(workshopItemOps) << "Successfully deleted workshop item:" << fileId;
            } else {
                qCWarning(workshopItemOps) << "Failed to delete workshop item:" << fileId
                           << "Result:" << pCallback->m_eResult;
            }
            emit workshopItemDeleted(success, QVariant::fromValue<quint64>(fileId)); }, this);
}

/*!
    \fn void SteamWorkshopItemOps::vote(const QVariant publishedFileID, bool voteUp)
    \brief Submits a thumbs-up (\a voteUp \c true) or thumbs-down
           (\a voteUp \c false) vote for the item identified by \a publishedFileID.
*/
void SteamWorkshopItemOps::vote(const QVariant publishedFileID, const bool voteUp)
{
    if (!m_workshop.checkOnline())
        return;

    SteamUGC()->SetUserItemVote(publishedFileID.toULongLong(), voteUp);
}

/*!
    \fn bool SteamWorkshopItemOps::isSubscribed(const QVariant publishedFileID) const
    \brief Returns \c true when the current user is subscribed to the Workshop
           item identified by \a publishedFileID.
*/
bool SteamWorkshopItemOps::isSubscribed(const QVariant publishedFileID) const
{
    if (!SteamUGC())
        return false;

    const auto state = SteamUGC()->GetItemState(publishedFileID.toULongLong());
    return (state & k_EItemStateSubscribed) != 0;
}

/*!
    \fn void SteamWorkshopItemOps::subscribeItem(const QVariant publishedFileID)
    \brief Subscribes the current user to the item identified by
           \a publishedFileID and refreshes the subscription count on
           \c SteamAccount.
*/
void SteamWorkshopItemOps::subscribeItem(const QVariant publishedFileID)
{
    if (!m_workshop.checkOnline())
        return;

    SteamUGC()->SubscribeItem(publishedFileID.toULongLong());
    m_workshop.steamAccount()->loadAmountSubscribedItems();
}

/*!
    \fn void SteamWorkshopItemOps::unsubscribeItem(const QVariant publishedFileID)
    \brief Unsubscribes the current user from the item identified by
           \a publishedFileID and refreshes the subscription count on
           \c SteamAccount.
*/
void SteamWorkshopItemOps::unsubscribeItem(const QVariant publishedFileID)
{
    if (!m_workshop.checkOnline())
        return;

    SteamUGC()->UnsubscribeItem(publishedFileID.toULongLong());
    m_workshop.steamAccount()->loadAmountSubscribedItems();
}

} // namespace ScreenPlayWorkshop

#include "moc_steamworkshopitemops.cpp"
