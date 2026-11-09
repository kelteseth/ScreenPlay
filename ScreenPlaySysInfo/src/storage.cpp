// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "storage.h"

#include <algorithm>

/*!
    \class Storage
    \inmodule ScreenPlaySysInfo
    \brief  .

*/
Storage::Storage(QObject* parent)
    : QAbstractListModel(parent)
{
    loadStorageDevices();
}

QHash<int, QByteArray> Storage::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { static_cast<int>(StorageRole::Name), "name" },
        { static_cast<int>(StorageRole::DisplayName), "displayName" },
        { static_cast<int>(StorageRole::IsReadOnly), "isReadOnly" },
        { static_cast<int>(StorageRole::IsReady), "isReady" },
        { static_cast<int>(StorageRole::IsRoot), "isRoot" },
        { static_cast<int>(StorageRole::IsValid), "isValid" },
        { static_cast<int>(StorageRole::BytesAvailable), "bytesAvailable" },
        { static_cast<int>(StorageRole::BytesTotal), "bytesTotal" },
        { static_cast<int>(StorageRole::BytesFree), "bytesFree" },
        { static_cast<int>(StorageRole::FileSystemType), "fileSystemType" },
    };
    return roles;
}

int Storage::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return m_storageInfoList.count();
}

QVariant Storage::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return QVariant();

    int row = index.row();
    if (row < 0 || row >= m_storageInfoList.count()) {
        return QVariant();
    }

    auto roleEnum = static_cast<StorageRole>(role);

    if (index.row() < rowCount()) {
        switch (roleEnum) {
        case StorageRole::Name:
            return m_storageInfoList.at(row).name();
        case StorageRole::DisplayName:
            return m_storageInfoList.at(row).displayName();
        case StorageRole::IsReadOnly:
            return m_storageInfoList.at(row).isReadOnly();
        case StorageRole::IsReady:
            return m_storageInfoList.at(row).isReady();
        case StorageRole::IsRoot:
            return m_storageInfoList.at(row).isRoot();
        case StorageRole::IsValid:
            return m_storageInfoList.at(row).isValid();
        case StorageRole::BytesAvailable:
            return m_storageInfoList.at(row).bytesAvailable();
        case StorageRole::BytesFree:
            return m_storageInfoList.at(row).bytesFree();
        case StorageRole::BytesTotal:
            return m_storageInfoList.at(row).bytesTotal();
        case StorageRole::FileSystemType:
            return m_storageInfoList.at(row).fileSystemType();
        }
    }

    return QVariant();
}

void Storage::refresh()
{
    const QVector<QStorageInfo> volumes = mountedDrives();
    const bool sameVolumes = std::ranges::equal(volumes, m_storageInfoList,
        [](const QStorageInfo& a, const QStorageInfo& b) { return a.rootPath() == b.rootPath(); });
    if (!sameVolumes) {
        beginResetModel();
        m_storageInfoList = volumes;
        endResetModel();
        return;
    }
    // Same drives as before: update in place so delegates (and their
    // animations) survive a periodic refresh.
    m_storageInfoList = volumes;
    if (!m_storageInfoList.isEmpty())
        emit dataChanged(index(0), index(m_storageInfoList.size() - 1));
}

void Storage::reset()
{
    beginResetModel();
    m_storageInfoList.clear();
    m_storageInfoList.squeeze();
    endResetModel();
}

void Storage::loadStorageDevices()
{
    const QVector<QStorageInfo> volumes = mountedDrives();
    if (volumes.isEmpty())
        return;
    beginInsertRows(QModelIndex(), 0, volumes.size() - 1);
    m_storageInfoList = volumes;
    endInsertRows();
}

// Linux and macOS mount dozens of pseudo and system volumes (tmpfs, snaps,
// the sealed macOS system snapshot); only real, user-visible drives belong in
// a disk widget.
QVector<QStorageInfo> Storage::mountedDrives()
{
    static const QList<QByteArray> pseudoFileSystems {
        "tmpfs", "devtmpfs", "squashfs", "overlay", "proc", "sysfs", "efivarfs", "autofs", "devfs", "nullfs"
    };
    QVector<QStorageInfo> drives;
    for (const QStorageInfo& storage : QStorageInfo::mountedVolumes()) {
        if (!storage.isValid() || !storage.isReady() || storage.bytesTotal() <= 0)
            continue;
        if (pseudoFileSystems.contains(storage.fileSystemType()))
            continue;
        const QString root = storage.rootPath();
        if (root.startsWith("/snap/") || root.startsWith("/boot") || root.startsWith("/System/Volumes/"))
            continue;
        drives.append(storage);
    }
    return drives;
}

#include "moc_storage.cpp"
