// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QMetaEnum>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QUrl>
#include <QVariant>
#include <QVariantList>

#include "ScreenPlayCore/PropertyHelpers.h"
#include "ScreenPlayCore/util.h"

/*!
    \class ProjectFile
    \brief In ScreenPlay every Wallpaper, Scene or Widget has an project.json to store its configuration.

*/
namespace ScreenPlay {

struct ProjectFile {

    bool init();
    static bool isSteamDownloadFolder(const QString& folderName, const QVariant& publishedFileID);
    bool isValid();

    QString title;
    QString description;
    // Filenames
    QString file; // myFancyVideo.mp
    QString preview;
    // Changes when the preview file does, so QML can load it past the image cache.
    qint64 previewModified = 0;
    QString previewGIF;
    QString previewWebP;
    // Path to project.json
    QFileInfo projectJsonFilePath;
    // Folder name
    QString folderName;
    // Website Wallpaper
    QUrl url;
    // Video Wallpaper
    ScreenPlay::Video::VideoCodec videoCodec;

    QVariant publishedFileID { 0 };
    // Steam owns this folder and replaces its content on updates.
    bool isSteamDownload = false;
    QStringList tags;

    ContentTypes::InstalledType type = ContentTypes::InstalledType::Unknown;
    ContentTypes::SearchType searchType = ContentTypes::SearchType::All;
    bool isNew = false;
    bool containsAudio = false;
    // Identifies shipped example content (loaded from the app's install dir
    // rather than the user's storage path). UserInstalled for normal content;
    // any other value marks read-only example content that cannot be deleted.
    ContentTypes::ExampleContent exampleContent = ContentTypes::ExampleContent::UserInstalled;
    QDateTime lastModified;
};
}
