// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/installedlistmodel.h"
#include "CMakeVariables.h"
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSet>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>

#include <QUrl>

Q_LOGGING_CATEGORY(installedListModel, "screenplay.installed.list.model")

namespace ScreenPlay {

/*!
    \class ScreenPlay::InstalledListModel
    \inmodule ScreenPlay
    \brief Lists all installed wallpapers, widgets etc. from a given Path.

    Currently we only support one path for the user content. Via a QFileSystemWatcher we
    automatically reload the list. Dynamic insert and remove is not yet implemented.
    Otherwhise it is a regular QAbstractListModel based list model.
*/

/*!
  \brief Constructor.
*/
InstalledListModel::InstalledListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

InstalledListModel::InstalledListModel(
    std::shared_ptr<GlobalVariables> globalVariables,
    std::shared_ptr<Settings> settings,
    std::shared_ptr<ContentUsageStore> contentUsageStore,
    QObject* parent)
    : QAbstractListModel(parent)
    , m_globalVariables { globalVariables }
    , m_settings { settings }
    , m_contentUsageStore { contentUsageStore }
{
    if (m_contentUsageStore) {
        QObject::connect(m_contentUsageStore.get(), &ContentUsageStore::favoriteChanged, this, [this](const QString& folderName) {
            notifyRolesChanged(folderName, { static_cast<int>(ScreenPlayItem::IsFavorite) });
        });
        QObject::connect(m_contentUsageStore.get(), &ContentUsageStore::usageChanged, this, [this](const QString& folderName) {
            notifyRolesChanged(folderName, { static_cast<int>(ScreenPlayItem::LastUsed), static_cast<int>(ScreenPlayItem::RecentUsageSeconds) });
        });
    }
    // The watcher holds handles on the folders, which would block the move.
    // App calls init() when the move is done.
    if (!m_settings || !m_settings->contentMigrationPending())
        init();
}

/*!
    \brief  Init function that needs to be called after the constructor because we need the
            GlobalVariables to finish loading.
*/
void InstalledListModel::init()
{
    const QStringList contentRoots { m_globalVariables->localStoragePath().toLocalFile(), m_globalVariables->steamWorkshopPath().toLocalFile() };
    for (const QString& projectsPath : contentRoots) {
        if (projectsPath.isEmpty())
            continue;

        // Watch the root content directory so that new workshop downloads (new subdirs) trigger a reload
        m_fileSystemWatcher.addPath(projectsPath);

        // Watch each existing content subfolder and its files
        for (const QFileInfo& subDir : QDir(projectsPath).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs)) {
            m_fileSystemWatcher.addPath(subDir.absoluteFilePath());
        }
        QDirIterator projectFilesIter(projectsPath, { "*.qml", "*.html", "*.css", "*.js", "*.png", "project.json" }, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
        while (projectFilesIter.hasNext()) {
            m_fileSystemWatcher.addPath(projectFilesIter.next());
        }
    }
    m_reloadLimiter.setInterval(500);
    m_reloadLimiter.setSingleShot(true);
    QObject::connect(&m_reloadLimiter, &QTimer::timeout, this, [this]() {
        reset();
    });

    auto restartTimer = [this]() {
        m_reloadLimiter.start();
    };

    QObject::connect(&m_fileSystemWatcher, &QFileSystemWatcher::directoryChanged, this, restartTimer);
    QObject::connect(&m_fileSystemWatcher, &QFileSystemWatcher::fileChanged, this, restartTimer);
}

void InstalledListModel::setCount(int count)
{
    if (m_count == count)
        return;

    m_count = count;
    emit countChanged(m_count);
}

/*!
    \brief Deleted the item from the local storage and removes it from the
    installed list. We wait for the qml engine to free all resources before
    we proceed. This like the preview.gif will be in use when clicking on an item
*/
bool InstalledListModel::deinstallItemAt(const QString& absoluteStoragePath)
{
    const QString path = Util().toLocal(absoluteStoragePath);
    int index = -1;
    for (int i = 0; i < m_screenPlayFiles.size(); ++i) {
        if (m_screenPlayFiles.at(i).projectJsonFilePath.path() == path) {
            index = i;
            break;
        }
    }

    if (index < 0 || index >= m_screenPlayFiles.count()) {
        qCWarning(installedListModel) << "Remove folder error, invalid index " << index;
        return false;
    }

    // Shipped example content is read-only. Guard here so nothing can delete
    // it even if the UI guard is bypassed.
    if (m_screenPlayFiles.at(index).exampleContent != ContentTypes::ExampleContent::UserInstalled) {
        qCWarning(installedListModel) << "Refusing to remove shipped example content at:" << path;
        return false;
    }

    beginRemoveRows(QModelIndex(), index, index);
    m_screenPlayFiles.removeAt(index);
    endRemoveRows();

    QTimer::singleShot(1000, this, [this, path]() {
        QDir dir(path);
        bool success = true;
        if (!dir.exists()) {
            qCWarning(installedListModel) << "Directory does not exist!" << dir;
            return;
        }

        // We must pause the QFileSystemWatcher to not trigger
        // a reload for every removed file
        m_fileSystemWatcher.blockSignals(true);
        for (auto& item : dir.entryInfoList(QDir::Files)) {
            if (!QFile::remove(item.absoluteFilePath())) {
                qCWarning(installedListModel) << "Unable to remove file:" << item;
                success = false;
                break;
            }
        }

        if (!success) {
            qCWarning(installedListModel) << "Could not remove folder content at: " << path;
            loadInstalledContent();
        }

        if (!dir.rmdir(path)) {
            qCWarning(installedListModel) << "Could not remove folder at: " << path;
            return;
        }

        // Add delay to the watcher, because it was trigger by
        // something when enabling after the removal.
        QTimer::singleShot(3000, this, [this]() {
            m_fileSystemWatcher.blockSignals(false);
        });
    });
    return true;
}

/*!
    \brief Returns the length of the installed items.
*/
int InstalledListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return m_screenPlayFiles.count();
}

/*!
    \brief Retruns the data member of the ProjectFile.
*/
QVariant InstalledListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return QVariant();

    const int row = index.row();
    if (row < 0 || row >= m_screenPlayFiles.count()) {
        return QVariant();
    }

    if (row < rowCount())
        switch (role) {
        case static_cast<int>(ScreenPlayItem::Title):
            return m_screenPlayFiles.at(row).title;
        case static_cast<int>(ScreenPlayItem::Preview):
            return m_screenPlayFiles.at(row).preview;
        case static_cast<int>(ScreenPlayItem::PreviewModified):
            return m_screenPlayFiles.at(row).previewModified;
        case static_cast<int>(ScreenPlayItem::PreviewGIF):
            return m_screenPlayFiles.at(row).previewGIF;
        case static_cast<int>(ScreenPlayItem::PreviewWebP):
            return m_screenPlayFiles.at(row).previewWebP;
        case static_cast<int>(ScreenPlayItem::Type):
            return QVariant::fromValue(m_screenPlayFiles.at(row).type);
        case static_cast<int>(ScreenPlayItem::FolderName):
            return m_screenPlayFiles.at(row).folderName;
        case static_cast<int>(ScreenPlayItem::FileId):
            return m_screenPlayFiles.at(row).file;
        case static_cast<int>(ScreenPlayItem::AbsoluteStoragePath):
            return QUrl::fromLocalFile(m_screenPlayFiles.at(row).projectJsonFilePath.dir().path());
        case static_cast<int>(ScreenPlayItem::PublishedFileID):
            return m_screenPlayFiles.at(row).publishedFileID;
        case static_cast<int>(ScreenPlayItem::IsSteamDownload):
            return m_screenPlayFiles.at(row).isSteamDownload;
        case static_cast<int>(ScreenPlayItem::Tags):
            return m_screenPlayFiles.at(row).tags;
        case static_cast<int>(ScreenPlayItem::IsNew):
            return m_screenPlayFiles.at(row).isNew;
        case static_cast<int>(ScreenPlayItem::ContainsAudio):
            return m_screenPlayFiles.at(row).containsAudio;
        case static_cast<int>(ScreenPlayItem::ExampleContent):
            return QVariant::fromValue(m_screenPlayFiles.at(row).exampleContent);
        case static_cast<int>(ScreenPlayItem::LastModified):
            return m_screenPlayFiles.at(row).lastModified;
        case static_cast<int>(ScreenPlayItem::SearchType):
            return QVariant::fromValue(m_screenPlayFiles.at(row).searchType);
        case static_cast<int>(ScreenPlayItem::IsFavorite):
            return m_contentUsageStore && m_contentUsageStore->usage(m_screenPlayFiles.at(row).folderName).favorite;
        case static_cast<int>(ScreenPlayItem::LastUsed):
            return m_contentUsageStore ? m_contentUsageStore->usage(m_screenPlayFiles.at(row).folderName).lastUsed : QDateTime { };
        case static_cast<int>(ScreenPlayItem::RecentUsageSeconds):
            return m_contentUsageStore ? m_contentUsageStore->usage(m_screenPlayFiles.at(row).folderName).recentSeconds : qint64 { 0 };
        }

    qCWarning(installedListModel) << "Unable to fetch value for row type:" << role;
    return QVariant();
}

/*!
    \brief Returns the variable names for QML.
*/
QHash<int, QByteArray> InstalledListModel::roleNames() const
{
    return {
        { static_cast<int>(ScreenPlayItem::Title), "title" },
        { static_cast<int>(ScreenPlayItem::Type), "type" },
        { static_cast<int>(ScreenPlayItem::Preview), "preview" },
        { static_cast<int>(ScreenPlayItem::PreviewModified), "previewModified" },
        { static_cast<int>(ScreenPlayItem::PreviewGIF), "previewGIF" },
        { static_cast<int>(ScreenPlayItem::PreviewWebP), "previewWebP" },
        { static_cast<int>(ScreenPlayItem::FolderName), "folderName" },
        { static_cast<int>(ScreenPlayItem::FileId), "file" },
        { static_cast<int>(ScreenPlayItem::AbsoluteStoragePath), "absoluteStoragePath" },
        { static_cast<int>(ScreenPlayItem::PublishedFileID), "publishedFileID" },
        { static_cast<int>(ScreenPlayItem::IsSteamDownload), "isSteamDownload" },
        { static_cast<int>(ScreenPlayItem::Tags), "tags" },
        { static_cast<int>(ScreenPlayItem::SearchType), "searchType" },
        { static_cast<int>(ScreenPlayItem::IsNew), "isNew" },
        { static_cast<int>(ScreenPlayItem::ContainsAudio), "containsAudio" },
        { static_cast<int>(ScreenPlayItem::ExampleContent), "exampleContent" },
        { static_cast<int>(ScreenPlayItem::LastModified), "lastModified" },
        { static_cast<int>(ScreenPlayItem::IsFavorite), "isFavorite" },
        { static_cast<int>(ScreenPlayItem::LastUsed), "lastUsed" },
        { static_cast<int>(ScreenPlayItem::RecentUsageSeconds), "recentUsageSeconds" }
    };
}

/*!
    \brief Loads all installed and default content.
           - Skips if the loadContentFuture is already running.
           - Skips projects.json without a "type" field.
*/
void InstalledListModel::loadInstalledContent()
{
    if (m_settings && m_settings->contentMigrationPending())
        return;
    if (m_isLoading) {
        qCInfo(installedListModel) << "loadInstalledContent is already running. Skip.";
        return;
    }
    m_isLoading = true;

    // Parse on a background thread, but only with values captured here: the
    // model, its watcher and count must be mutated on the GUI thread, where
    // the QML view reads them. The watcher's finished signal brings the
    // result back.
    QString installedPath;
    if (!m_settings || m_settings->includeUserContent())
        installedPath = m_globalVariables->localStoragePath().toLocalFile();
    QString steamPath;
    if (!m_settings || m_settings->includeSteamContent())
        steamPath = m_globalVariables->steamWorkshopPath().toLocalFile();
    if (steamPath == installedPath)
        steamPath.clear();
    QString examplesPath;
    // Shipped example content lives next to the executable and is loaded
    // read-only (non-deletable). Skip when the user opted out, or when the
    // storage path already points at the example dir (dev builds).
    if (m_settings && m_settings->includeExampleContent()) {
        examplesPath = m_globalVariables->examplesPath().toLocalFile();
        if (examplesPath == m_globalVariables->localStoragePath().toLocalFile() || !QDir(examplesPath).exists())
            examplesPath.clear();
    }

    m_loadContentFutureWatcher.setFuture(QtConcurrent::run([installedPath, steamPath, examplesPath]() {
        QVector<ProjectFile> projectFiles;
        QSet<QString> loadedFolders;
        auto loadFiles = [&](const QString& path, bool asExample) {
            const QFileInfoList list = QDir(path).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs);

            for (const QFileInfo& item : list) {
                const QString folderName = item.baseName();
                const QString absoluteFilePath = path + "/" + folderName + "/project.json";

                if (!QFile::exists(absoluteFilePath))
                    continue;

                // The user's own copy of a folder wins over a Workshop download
                // or shipped example of the same name, which load later.
                if (loadedFolders.contains(folderName))
                    continue;

                ProjectFile projectFile;
                projectFile.projectJsonFilePath = QFileInfo(absoluteFilePath);
                if (!projectFile.init())
                    continue;
                projectFile.exampleContent = asExample
                    ? ContentTypes::exampleContentFromFolderName(folderName)
                    : ContentTypes::ExampleContent::UserInstalled;
                projectFiles.append(std::move(projectFile));
                loadedFolders.insert(folderName);
            }
        };
        if (!installedPath.isEmpty())
            loadFiles(installedPath, false);
        if (!steamPath.isEmpty())
            loadFiles(steamPath, false);
        if (!examplesPath.isEmpty())
            loadFiles(examplesPath, true);
        return projectFiles;
    }));

    QObject::connect(&m_loadContentFutureWatcher, &QFutureWatcher<QVector<ProjectFile>>::finished, this, [this]() {
        const QVector<ProjectFile> projectFiles = m_loadContentFutureWatcher.result();
        if (!projectFiles.isEmpty()) {
            beginInsertRows(QModelIndex(), m_screenPlayFiles.size(), m_screenPlayFiles.size() + projectFiles.size() - 1);
            m_screenPlayFiles.append(projectFiles);
            endInsertRows();
        }
        setCount(m_screenPlayFiles.size());

        // Register any newly downloaded content directories with the watcher.
        const QStringList contentRoots { m_globalVariables->localStoragePath().toLocalFile(), m_globalVariables->steamWorkshopPath().toLocalFile() };
        const QStringList alreadyWatched = m_fileSystemWatcher.directories() + m_fileSystemWatcher.files();
        for (const QString& rootPath : contentRoots) {
            if (rootPath.isEmpty())
                continue;
            if (!alreadyWatched.contains(rootPath))
                m_fileSystemWatcher.addPath(rootPath);
            for (const QFileInfo& subDir : QDir(rootPath).entryInfoList(QDir::NoDotAndDotDot | QDir::AllDirs)) {
                if (!alreadyWatched.contains(subDir.absoluteFilePath()))
                    m_fileSystemWatcher.addPath(subDir.absoluteFilePath());
                QDirIterator newFilesIter(subDir.absoluteFilePath(), { "*.qml", "*.html", "*.css", "*.js", "*.png", "project.json" }, QDir::Files | QDir::NoSymLinks);
                while (newFilesIter.hasNext()) {
                    const QString fp = newFilesIter.next();
                    if (!alreadyWatched.contains(fp))
                        m_fileSystemWatcher.addPath(fp);
                }
            }
        }

        m_isLoading = false;
        emit installedLoadingFinished(); }, Qt::SingleShotConnection);
}

/*!
    \brief Used for receiving values from qml. One must add all new fields
           when adding new roles to this model.
*/
QVariantMap InstalledListModel::get(const QString& folderName) const
{
    if (folderName.isEmpty()) {
        qCCritical(installedListModel) << "Invalid (empty) folder name";
        return { };
    }

    if (m_screenPlayFiles.count() == 0)
        return { };

    for (const auto& item : m_screenPlayFiles) {
        if (item.folderName == folderName) {
            QVariantMap map;
            map.insert("title", item.title);
            map.insert("preview", item.preview);
            map.insert("previewModified", item.previewModified);
            map.insert("previewGIF", item.previewGIF);
            map.insert("previewWebP", item.previewWebP);
            map.insert("file", item.file);
            map.insert("type", QVariant::fromValue(item.type));
            map.insert("absoluteStoragePath", QUrl::fromLocalFile(item.projectJsonFilePath.dir().path()).toString());
            map.insert("publishedFileID", item.publishedFileID);
            map.insert("isSteamDownload", item.isSteamDownload);
            map.insert("isNew", item.isNew);
            map.insert("containsAudio", item.containsAudio);
            map.insert("exampleContent", QVariant::fromValue(item.exampleContent));
            map.insert("lastModified", item.lastModified);
            if (m_contentUsageStore) {
                const ContentUsage usage = m_contentUsageStore->usage(item.folderName);
                map.insert("isFavorite", usage.favorite);
                map.insert("lastUsed", usage.lastUsed);
                map.insert("recentUsageSeconds", usage.recentSeconds);
            }
            return map;
        }
    }

    qCWarning(installedListModel) << "Installed item not found for: " << folderName;

    return { };
}

bool InstalledListModel::setFavorite(const QString& folderName, const bool favorite)
{
    return m_contentUsageStore && m_contentUsageStore->setFavorite(folderName, favorite);
}

void InstalledListModel::notifyRolesChanged(const QString& folderName, const QList<int>& roles)
{
    const auto it = std::ranges::find(std::as_const(m_screenPlayFiles), folderName, &ProjectFile::folderName);
    if (it == m_screenPlayFiles.cend())
        return;
    const QModelIndex changed = index(static_cast<int>(std::distance(m_screenPlayFiles.cbegin(), it)));
    emit dataChanged(changed, changed, roles);
}

/*!
    \brief Removes all entires and loads it again.
*/
void InstalledListModel::reset()
{
    if (m_isLoading) {
        qCInfo(installedListModel) << "loadInstalledContent is already running. Skip.";
        return;
    }
    beginResetModel();
    m_screenPlayFiles.clear();
    m_screenPlayFiles.squeeze();
    endResetModel();
    loadInstalledContent();
}
}

#include "moc_installedlistmodel.cpp"
