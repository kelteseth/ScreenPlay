// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFutureWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <array>
#include <optional>

#include "ScreenPlayCore/steamenumsgenerated.h"
#include "steam/steam_api.h"

#include "steamasynccall.h"
#include "steamtagarray.h"
#include "ugcquerybuilder.h"
#include "workshopitemdetail.h"

namespace ScreenPlayWorkshop {

class SteamWorkshop;

class SteamWorkshopItemOps : public QObject {
    Q_OBJECT
    QML_UNCREATABLE("Created by SteamWorkshop")

public:
    explicit SteamWorkshopItemOps(SteamWorkshop& workshop, quint64 appID);

    Q_INVOKABLE void requestWorkshopItemDetails(const QVariant publishedFileID);
    Q_INVOKABLE void requestProfileItemDetails(const QVariant publishedFileID);

    Q_INVOKABLE void updateItemMetadata(const QVariant publishedFileID, const QString& title,
        const QString& description, const QStringList& tags, int visibility = -1);
    Q_INVOKABLE void updateItemContent(const QVariant publishedFileID, const QString& changeNote);
    Q_INVOKABLE QVariantMap getContentUpdateProgress() const;
    Q_INVOKABLE QString ownCopyPath(const QVariant publishedFileID) const;
    Q_INVOKABLE QUrl ownCopyPreviewUrl(const QString& ownFolder) const;
    Q_INVOKABLE void createOwnCopy(const QVariant publishedFileID, const QString& title,
        const QString& description, const QStringList& tags);

    Q_INVOKABLE void deleteItem(const QVariant publishedFileID);
    Q_INVOKABLE void vote(const QVariant publishedFileID, bool voteUp);
    Q_INVOKABLE bool isSubscribed(const QVariant publishedFileID) const;
    Q_INVOKABLE void subscribeItem(const QVariant publishedFileID);
    Q_INVOKABLE void unsubscribeItem(const QVariant publishedFileID);

    Q_INVOKABLE QVariantMap getItemInstallInfo(const QVariant publishedFileID) const;
    Q_INVOKABLE QVariantList getFolderFileList(const QString& path) const;
    Q_INVOKABLE void requestFileChanges(const QVariant publishedFileID, const QString& ownFolder, const QString& downloadFolder);
    Q_INVOKABLE void requestUnpublishedChanges(const QVariantList& publishedFileIDs);

    void setContentRoot(const QString& contentRoot) { m_contentRoot = contentRoot; }

signals:
    void requestItemDetailReturned(const WorkshopItemDetail& detail);
    void requestProfileItemDetailReturned(const WorkshopProfileItemDetail& detail);
    void workshopItemMetadataUpdated(bool success, QVariant publishedFileID, int eResult);
    void workshopItemContentUpdated(bool success, QVariant publishedFileID, int eResult);
    void workshopItemContentUpdateProgress(float progress, int status);
    void workshopItemDeleted(bool success, QVariant publishedFileID);
    void ownCopyCreated(bool success, QVariant publishedFileID);
    void fileChangesReady(QVariant publishedFileID, QVariantList files);
    void unpublishedChangesReady(QStringList publishedFileIDs);

private:
    SteamWorkshop& m_workshop;
    quint64 m_appID;
    UGCUpdateHandle_t m_contentUpdateHandle = k_UGCUpdateHandleInvalid;
    QString m_contentRoot;
    QFutureWatcher<std::optional<QString>> m_ownCopyWatcher;
    QFutureWatcher<QVariantList> m_fileChangesWatcher;
    QVariant m_fileChangesFileID;
    QFutureWatcher<QStringList> m_unpublishedChangesWatcher;
};

} // namespace ScreenPlayWorkshop
