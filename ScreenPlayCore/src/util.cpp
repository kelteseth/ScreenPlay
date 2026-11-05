// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/util.h"
#include "CMakeVariables.h"
#include "core/qcoroprocess.h"

#include <QBuffer>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QJsonParseError>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>

Q_LOGGING_CATEGORY(coreUtil, "screenplay.core.util")

/*!
    \module ScreenPlayCore
    \title ScreenPlayCore
    \brief Module for ScreenPlayCore.
*/
/*!
    \namespace ScreenPlay
    \inmodule ScreenPlayCore
    \brief Namespace for ScreenPlayCore.
*/

namespace ScreenPlay {

Util::Util(
    QObject* parent)
    : QObject { parent }
{
}

/*!
  \brief Opens a json file (absolute path) and tries to convert it to a QJsonObject.
  Returns std::nullopt when not successful.
*/
std::optional<QJsonObject> Util::openJsonFileToObject(const QString& path) const
{
    auto jsonString = openJsonFileToString(path);

    if (!jsonString.has_value()) {
        return std::nullopt;
    }

    QJsonDocument jsonDocument;
    QJsonParseError parseError { };
    jsonDocument = QJsonDocument::fromJson(jsonString->toUtf8(), &parseError);

    if (!(parseError.error == QJsonParseError::NoError)) {
        qCWarning(coreUtil) << "Settings Json Parse Error: " << parseError.errorString();
        return std::nullopt;
    }

    return jsonDocument.object();
}

/*!
    \brief Writes a QJsonObject into a given file. It defaults to truncate the file
           or you can set it to append to an existing file.
*/
bool Util::writeJsonObjectToFile(const QString& absoluteFilePath, const QJsonObject& object, bool truncate)
{
    // Truncating the real file in place leaves it empty or zero-filled when the
    // system dies before the cache is flushed. QSaveFile syncs a temp file and
    // swaps it in, so a crash keeps either the old or the new content.
    if (truncate) {
        QSaveFile file(absoluteFilePath);
        if (!file.open(QIODevice::WriteOnly)) {
            qCWarning(coreUtil) << "Could not open out file!" << file.errorString();
            return false;
        }
        file.write(QJsonDocument(object).toJson());
        if (!file.commit()) {
            qCWarning(coreUtil) << "Could not write" << absoluteFilePath << file.errorString();
            return false;
        }
        return true;
    }

    QFile configTmp;
    configTmp.setFileName(absoluteFilePath);
    if (!configTmp.open(QIODevice::ReadWrite | QIODevice::Append)) {
        qCWarning(coreUtil) << "Could not open out file!" << configTmp.errorString();
        return false;
    }

    QTextStream out(&configTmp);
    out.setEncoding(QStringConverter::Utf8);
    out << QJsonDocument(object).toJson();

    configTmp.close();
    return true;
}

/*!
  \brief Takes ownership of \a obj and \a name. Tries to save into a text file
    with of name.
*/
bool Util::writeSettings(const QJsonObject& obj, const QString& absolutePath)
{
    QFile file { absolutePath };
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(coreUtil) << "Could not open" << absolutePath;
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    QJsonDocument doc(obj);

    out << doc.toJson();

    file.close();
    return true;
}
/*!
  \brief Tries to save into a text file with absolute path.
*/
bool Util::writeFile(const QString& text, const QString& absolutePath)
{
    QFile file { absolutePath };
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(coreUtil) << "Could not open" << absolutePath;
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << text;

    file.close();
    return true;
}
/*!
  \brief Tries to save into a text file with absolute path.
*/
bool Util::writeFileFromQrc(const QString& qrcPath, const QString& absolutePath)
{

    QFile file { absolutePath };
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(coreUtil) << "Could not open" << absolutePath;
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    QFile qrc(qrcPath);
    if (!qrc.open(QIODevice::ReadOnly)) {
        qCDebug(coreUtil) << "Could not open QRC file" << qrcPath;
        file.close();
        return false;
    }

    QTextStream in(&qrc);
    // Read line by line to avoid CLRF/LF issues
    while (!in.atEnd()) {
        out << in.readLine() << "\n";
    }

    qrc.close();
    file.close();
    return true;
}
/*!
  \brief  Opens a json file (absolute path) and tries to convert it to a QString.
  Returns std::nullopt when not successful.
*/
std::optional<QString> Util::openJsonFileToString(const QString& path) const
{
    QFile file;
    file.setFileName(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCWarning(coreUtil) << "Unable to open file: " << path << file.errorString();
        return std::nullopt;
    }
    QString fileContent = file.readAll();
    file.flush();
    file.close();

    return { fileContent };
}

/*!
  \brief Generates a (non secure) random string with the default length of 32. Can contain:
  \list
    \li A-Z
    \li a-z
    \li 0-9
   \endlist
*/
QString Util::generateRandomString(quint32 length)
{
    const QString possibleCharacters {
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    };
    const auto radomGen = QRandomGenerator::system();

    QString randomString;
    for (quint32 i = 0; i < length; ++i) {
        const int index = radomGen->bounded(possibleCharacters.length());
        const QChar nextChar = possibleCharacters.at(index);
        randomString.append(nextChar);
    }
    return randomString;
}

/*!
  \brief Return .exe on windows otherwise empty string.
*/
QString Util::executableBinEnding()
{
    return QOperatingSystemVersion::currentType() == QOperatingSystemVersion::Windows ? ".exe" : "";
}

namespace {
    /*!
      \brief Absolute path to an ffmpeg-family tool (\a baseName is "ffmpeg" or
             "ffprobe") shipped next to the application executable.
    */
    QString bundledFFmpegToolPath(const QString& baseName)
    {
        const QString suffix = QOperatingSystemVersion::currentType() == QOperatingSystemVersion::Windows
            ? QStringLiteral(".exe")
            : QString();
        return QGuiApplication::applicationDirPath() + QLatin1Char('/') + baseName + suffix;
    }

    /*!
      \brief Returns the bundled tool path when it exists next to the application
             executable, otherwise the bare name resolved via the system PATH.
    */
    QString resolveFFmpegTool(const QString& baseName)
    {
        const QString bundled = bundledFFmpegToolPath(baseName);
        return QFileInfo::exists(bundled) ? bundled : baseName;
    }
}

/*!
  \brief True when an ffmpeg binary is shipped next to the application
         executable. This is the case on Windows/macOS deploy builds and on the
         self-contained Linux AppImage, where ffmpeg/ffprobe are copied into the
         application directory. When false (e.g. a plain Linux developer build)
         the system PATH is used instead.
*/
bool Util::isFFmpegBundled()
{
    return QFileInfo::exists(bundledFFmpegToolPath(QStringLiteral("ffmpeg")));
}

/*!
  \brief Returns the path used to invoke ffmpeg: the bundled binary next to the
         application executable when present (Windows/macOS deploy and the Linux
         AppImage), otherwise the bare name resolved via the system PATH.
*/
QString Util::ffmpegExecutable()
{
    return resolveFFmpegTool(QStringLiteral("ffmpeg"));
}

/*!
  \brief Returns the path used to invoke ffprobe.
         Same resolution rules as ffmpegExecutable().
*/
QString Util::ffprobeExecutable()
{
    return resolveFFmpegTool(QStringLiteral("ffprobe"));
}

/*!
  \brief Returns the path to the bundled example Content directory shipped
         with ScreenPlay (not the user's downloaded/local storage path).
         Dev builds resolve to the in-source Content folder (SCREENPLAY_SOURCE_DIR);
         deploy builds resolve relative to the application binary
         (Contents/Resources/Content on macOS, /Content next to the exe elsewhere).
*/
QString Util::bundledExampleContentPath()
{
    if (SCREENPLAY_DEPLOY_VERSION) {
        using QOsv = QOperatingSystemVersion;
        if (QOsv::currentType() == QOsv::MacOS) {
            // ScreenPlay.app/Contents/MacOS/exe → ScreenPlay.app/Contents/Resources/Content
            return QGuiApplication::applicationDirPath() + QStringLiteral("/../Resources/Content");
        }
        // bin/exe → bin/Content
        return QGuiApplication::applicationDirPath() + QStringLiteral("/Content");
    }
    return QStringLiteral(SCREENPLAY_SOURCE_DIR) + QStringLiteral("/Content");
}

/*!
  \brief Registers the fonts bundled with the manager (assets/fonts, or
         Contents/Resources/fonts on macOS) with QFontDatabase, so its QML
         renders in the font requested by qtquickcontrols2.conf instead of the
         system default.

  On Windows this costs about 110 MB of private memory per process: the
  DirectWrite font database copies a font's data once per face
  (QTBUG-140447), and Google Sans Flex has 18 named instances. The wallpaper
  and widget processes therefore do not call it, since one runs per
  wallpaper and widget.
*/
void Util::loadBundledFonts()
{
    const QString appDir = QGuiApplication::applicationDirPath();
    const QStringList candidates {
#if defined(Q_OS_MACOS)
        appDir + "/../Resources/fonts/",
#endif
        appDir + "/assets/fonts/",
    };
    const auto found = std::ranges::find_if(candidates, [](const QString& path) {
        const QDir dir(path);
        return dir.exists() && !dir.isEmpty();
    });
    if (found == candidates.end()) {
        qCWarning(coreUtil) << "Unable to find bundled fonts in:" << candidates;
        return;
    }
    QDirIterator it(*found, { "*.ttf", "*.otf" }, QDir::Files);
    while (it.hasNext())
        QFontDatabase::addApplicationFont(it.next());
}

/*!
  \brief Absolute path of the app's INI settings file, stored next to
  profiles.json in AppLocalDataLocation. This is the single source of truth for
  the app settings store, shared by every default place that used to read the
  registry.
*/
QString Util::settingsFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/settings.ini");
}

/*!
  \brief Return .exe on windows, .app on osx otherwise empty string.
*/
QString Util::executableAppEnding()
{

    auto osType = QOperatingSystemVersion::currentType();
    if (osType == QOperatingSystemVersion::Windows) {
        return ".exe";
    }
    if (osType == QOperatingSystemVersion::MacOS) {
        return ".app";
    }
    return "";
}

/*!
  \brief Parses a version from a given QString. The QString must be looke like this:
  1.0.0 - Major.Minor.Patch. A fixed position is used for parsing (at 0,2,4).
  Return std::nullopt when not successful.
*/
std::optional<QVersionNumber> Util::getVersionNumberFromString(const QString& str)
{
    // Must be: Major.Minor.Patch
    bool okMajor { false };
    bool okMinor { false };
    bool okPatch { false };

    int major = QString(str.at(0)).toInt(&okMajor);
    int minor = QString(str.at(2)).toInt(&okMinor);
    int patch = QString(str.at(4)).toInt(&okPatch);

    if (okMajor && okMinor && okPatch) {
        return std::nullopt;
    }

    return QVersionNumber(major, minor, patch);
}

/*!
  \brief Parses a QByteArray to a QJsonObject. If returns and std::nullopt on failure.
*/
std::optional<QJsonObject> Util::parseQByteArrayToQJsonObject(const QByteArray& byteArray)
{
    QJsonObject obj;
    QJsonParseError err { };
    QJsonDocument doc = QJsonDocument::fromJson(byteArray, &err);

    if (err.error == QJsonParseError::NoError) {
        obj = doc.object();
        return { obj };
    }

    return std::nullopt;
}

/*!
    \brief Helper function to append a QStringList into a QString with a space between the items.
*/
QString Util::toString(const QStringList& list) const
{
    QString out;
    for (const auto& string : list) {
        out += " " + string;
    }
    return out;
}

/*!
    \brief Helper function to be used to print QJsonObjects. USe noquote!
     qCDebug(coreUtil).noquote() << Util().toString(projectSettingsListModelProperties);
*/
QString Util::toString(const QJsonObject& obj, int indent)
{
    const auto formatValue = [](const QJsonValue& value) -> QString {
        switch (value.type()) {
        case QJsonValue::Bool:
            return value.toBool() ? "true" : "false";
        case QJsonValue::Double:
            return QString::number(value.toDouble());
        case QJsonValue::String:
            return "\"" + value.toString() + "\"";
        case QJsonValue::Null:
            return "null";
        default:
            return QString();
        }
    };

    const std::function<QString(const QJsonObject&, int)> formatObject =
        [&formatValue, &formatObject](const QJsonObject& obj, int indent) -> QString {
        QString indentStr(indent, ' ');
        QString output = "{\n";

        QJsonObject::const_iterator it;
        for (it = obj.begin(); it != obj.end(); ++it) {
            output += indentStr + "  \"" + it.key() + "\": ";

            switch (it.value().type()) {
            case QJsonValue::Object:
                output += formatObject(it.value().toObject(), indent + 2);
                break;

            case QJsonValue::Array: {
                QJsonArray arr = it.value().toArray();
                output += "[\n";
                for (int i = 0; i < arr.size(); ++i) {
                    output += indentStr + "    ";
                    if (arr[i].isObject()) {
                        output += formatObject(arr[i].toObject(), indent + 4);
                    } else {
                        output += formatValue(arr[i]);
                    }
                    if (i < arr.size() - 1)
                        output += ",";
                    output += "\n";
                }
                output += indentStr + "  ]";
                break;
            }

            default:
                output += formatValue(it.value());
            }

            if (std::next(it) != obj.end())
                output += ",";
            output += "\n";
        }

        output += indentStr + "}";
        return output;
    };

    return formatObject(obj, indent);
}

/*!
  \brief Util function that converts a QVector of Strings into a QJsonArray.
*/
QJsonArray Util::fillArray(const QVector<QString>& items)
{
    QJsonArray array;
    for (const QString& item : items) {
        array.append(item);
    }
    return array;
}

/*!
  \brief Maps the Search type to an installed type. Used for filtering the installed content.
*/
ScreenPlay::ContentTypes::SearchType Util::getSearchTypeFromInstalledType(const ScreenPlay::ContentTypes::InstalledType type)
{
    using namespace ScreenPlay;
    switch (type) {
    case ContentTypes::InstalledType::GodotWallpaper:
        return ContentTypes::SearchType::Godot;
    case ContentTypes::InstalledType::QMLWallpaper:
        return ContentTypes::SearchType::QML;
    case ContentTypes::InstalledType::HTMLWallpaper:
    case ContentTypes::InstalledType::WebsiteWallpaper:
        return ContentTypes::SearchType::HTML;
    case ContentTypes::InstalledType::VideoWallpaper:
    case ContentTypes::InstalledType::GifWallpaper:
        return ContentTypes::SearchType::Wallpaper;
    case ContentTypes::InstalledType::HTMLWidget:
    case ContentTypes::InstalledType::QMLWidget:
        return ContentTypes::SearchType::Widget;
    case ContentTypes::InstalledType::Unknown:
    default:
        return ContentTypes::SearchType::All;
    }
}

/*!
    \brief Maps the installed type from a QString to an enum. Used for parsing the project.json.
*/
std::optional<ScreenPlay::ContentTypes::InstalledType> Util::getInstalledTypeFromString(const QString& type)
{
    using namespace ScreenPlay;
    if (type.endsWith("Wallpaper", Qt::CaseInsensitive)) {
        if (type.startsWith("video", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::VideoWallpaper;
        }
        if (type.startsWith("qml", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::QMLWallpaper;
        }
        if (type.startsWith("html", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::HTMLWallpaper;
        }
        if (type.startsWith("godot", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::GodotWallpaper;
        }
        if (type.startsWith("website", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::WebsiteWallpaper;
        }
        if (type.startsWith("gif", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::GifWallpaper;
        }
    }

    if (type.endsWith("Widget", Qt::CaseInsensitive)) {
        if (type.startsWith("qml", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::QMLWidget;
        }
        if (type.startsWith("html", Qt::CaseInsensitive)) {
            return ContentTypes::InstalledType::HTMLWidget;
        }
    }

    return std::nullopt;
}

/*!
    \brief Maps the video codec type from a QString to an enum. Used for parsing the project.json.
*/
std::optional<ScreenPlay::Video::VideoCodec> Util::getVideoCodecFromString(const QString& type)
{
    if (type.isEmpty())
        return std::nullopt;

    if (type.contains("vp8", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::VP8;

    if (type.contains("vp9", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::VP9;

    if (type.contains("av1", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::AV1;

    if (type.contains("h264", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::H264;

    if (type.contains("h265", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::H265;

    if (type.contains("mjpeg", Qt::CaseInsensitive))
        return ScreenPlay::Video::VideoCodec::MJPEG;

    return std::nullopt;
}

/*!
    \brief Converts the given \a url string to a local file path.
*/
QString Util::toLocal(const QString& urlString) const
{
    return QUrl(urlString).toLocalFile();
}

QString Util::toLocal(const QUrl& url) const
{
    return url.toLocalFile();
}

/*!
    \brief Reads the project.json in the given content folder into a QVariantMap
           (title, description, file, tags, ...). Empty map if it cannot be read.
*/
QVariantMap Util::readProjectJson(const QUrl& projectFolder) const
{
    const auto jsonObjOpt = openJsonFileToObject(projectFolder.toLocalFile() + "/project.json");
    if (!jsonObjOpt.has_value())
        return { };
    return jsonObjOpt.value().toVariantMap();
}

/*!
    \brief Returns the path of \a file relative to \a projectFolder. Empty if
           the file is outside of that folder.
*/
QString Util::projectRelativePath(const QUrl& projectFolder, const QUrl& file) const
{
    const QString relative = QDir(projectFolder.toLocalFile()).relativeFilePath(file.toLocalFile());
    // On another drive relativeFilePath() returns the absolute path.
    if (relative == ".." || relative.startsWith("../") || QDir::isAbsolutePath(relative))
        return { };
    return relative;
}

/*!
    \brief Returns the \c fpsLimit from the project.json in \a projectFolder:
           the highest frame rate the content needs. 0 when it sets none.
*/
int Util::projectFpsLimit(const QString& projectFolder) const
{
    const auto jsonObjOpt = openJsonFileToObject(projectFolder + "/project.json");
    if (!jsonObjOpt.has_value())
        return 0;
    return std::max(0, jsonObjOpt.value().value("fpsLimit").toInt(0));
}

/*!
    \brief Returns the frame rate cap a wallpaper renders at. 0 means unlimited.

    A per-wallpaper choice (\a wallpaperFpsLimit >= 0) always wins. Otherwise
    the global setting applies, capped by what the content says it needs
    (\a projectFpsLimit), so slow content does not render at 144 Hz by default
    while a lower global limit, for example to save battery, still holds.
*/
int Util::effectiveFpsLimit(int wallpaperFpsLimit, int globalFpsLimit, int projectFpsLimit) const
{
    if (wallpaperFpsLimit >= 0)
        return wallpaperFpsLimit;
    if (projectFpsLimit <= 0)
        return globalFpsLimit;
    if (globalFpsLimit <= 0)
        return projectFpsLimit;
    return std::min(globalFpsLimit, projectFpsLimit);
}

/*!
    \brief Merges the given fields into the project.json in the given content
           folder, preserving all other fields. Returns true on success.
*/
bool Util::writeProjectJson(const QUrl& projectFolder, const QVariantMap& fields)
{
    const QString path = projectFolder.toLocalFile() + "/project.json";
    const auto jsonObjOpt = openJsonFileToObject(path);
    if (!jsonObjOpt.has_value())
        return false;

    QJsonObject object = jsonObjOpt.value();
    const QJsonObject patch = QJsonObject::fromVariantMap(fields);
    for (auto it = patch.constBegin(); it != patch.constEnd(); ++it)
        object[it.key()] = it.value();

    return writeJsonObjectToFile(path, object, true);
}

/*!
    \brief Stores an image file in the given content folder as preview.png,
           replacing any existing one. Returns true on success.

    The image is re-encoded, so a picked JPEG really becomes a PNG. If the
    project has a previewThumbnail, that file is replaced with a 320x180 copy,
    because the Installed list shows it instead of the preview.
*/
bool Util::setPreviewImage(const QUrl& sourceImage, const QUrl& projectFolder)
{
    const QString source = sourceImage.toLocalFile();
    if (source.isEmpty() || !QFile::exists(source)) {
        qCWarning(coreUtil) << "Preview image does not exist:" << sourceImage;
        return false;
    }

    const QString destination = projectFolder.toLocalFile() + "/preview.png";

    // Re-saving an already-captured preview.png onto itself: nothing to copy.
    if (QFileInfo(source) == QFileInfo(destination))
        return true;

    // Decode fully before touching the destination so a bad source cannot
    // leave a truncated preview.png behind.
    const QImage image(source);
    if (image.isNull()) {
        qCWarning(coreUtil) << "Could not decode preview image:" << source;
        return false;
    }

    // Overwrite in place rather than remove()+copy() so a QFileSystemWatcher on
    // preview.png keeps firing - deleting the file would drop the watched path.
    QFile dst(destination);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCWarning(coreUtil) << "Could not open preview for writing:" << destination << dst.errorString();
        return false;
    }
    if (!image.save(&dst, "PNG")) {
        qCWarning(coreUtil) << "Could not write preview:" << destination << dst.errorString();
        return false;
    }

    const auto project = openJsonFileToObject(projectFolder.toLocalFile() + "/project.json");
    if (!project.has_value())
        return false;
    const QString thumbnailName = project->value("previewThumbnail").toString();
    if (thumbnailName.isEmpty())
        return true;

    // project.json can come from the Workshop, so its file name must not lead
    // out of the content folder.
    const QFileInfo thumbnail(projectFolder.toLocalFile() + "/" + QFileInfo(thumbnailName).fileName());
    // Older projects use one file for both, which has to stay full size.
    if (thumbnail == QFileInfo(destination))
        return true;

    constexpr QSize thumbnailSize(320, 180);
    const QImage scaled = image.scaled(thumbnailSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QPoint cropStart((scaled.width() - thumbnailSize.width()) / 2, (scaled.height() - thumbnailSize.height()) / 2);

    // Encode before opening: the name may not be an image format at all, and
    // opening would already have emptied that file.
    QByteArray encoded;
    QBuffer buffer(&encoded);
    buffer.open(QIODevice::WriteOnly);
    if (!scaled.copy(QRect(cropStart, thumbnailSize)).save(&buffer, thumbnail.suffix().toLatin1().constData(), 90)) {
        qCWarning(coreUtil) << "Could not encode preview thumbnail:" << thumbnail.absoluteFilePath();
        return false;
    }

    QFile thumbnailFile(thumbnail.absoluteFilePath());
    if (!thumbnailFile.open(QIODevice::WriteOnly | QIODevice::Truncate) || thumbnailFile.write(encoded) != encoded.size()) {
        qCWarning(coreUtil) << "Could not write preview thumbnail:" << thumbnail.absoluteFilePath() << thumbnailFile.errorString();
        return false;
    }
    return true;
}

/*!
    \brief Returns a list of available wallpaper types like videoWallpaper.
*/
QStringList Util::getAvailableWallpaper() const
{
    return {
        "qmlWallpaper",
        "htmlWallpaper",
        "videoWallpaper",
        "godotWallpaper",
        "gifWallpaper",
        "websiteWallpaper"
    };
}

/*!
    \brief Returns a list of available widget types like qmlWidget.
*/
QStringList Util::getAvailableWidgets() const
{
    return {
        "qmlWidget",
        "htmlWidget",
    };
}

/*!
    \brief Returns a combined list of available widgets and wallpaper types.
*/
QStringList Util::getAvailableTypes() const
{
    return { getAvailableWallpaper() + getAvailableWidgets() };
}

/*!
    \brief Returns true of the given type is a wallpaper.
*/
bool Util::isWallpaper(const ScreenPlay::ContentTypes::InstalledType type) const
{
    using namespace ScreenPlay;
    using enum ContentTypes::InstalledType;
    return (type == VideoWallpaper
        || type == QMLWallpaper
        || type == HTMLWallpaper
        || type == GifWallpaper
        || type == WebsiteWallpaper
        || type == GodotWallpaper);
}

/*!
    \brief Returns true of the given type is a widget.
*/
bool Util::isWidget(const ScreenPlay::ContentTypes::InstalledType type) const
{
    using namespace ScreenPlay;
    using enum ContentTypes::InstalledType;
    return (type == QMLWidget || type == HTMLWidget);
}
/*!
    \brief Returns true of the given type is a isScene.
*/
bool Util::isScene(const ScreenPlay::ContentTypes::InstalledType type) const
{
    using namespace ScreenPlay;
    using enum ContentTypes::InstalledType;
    return (type == HTMLWallpaper
        || type == QMLWallpaper
        || type == WebsiteWallpaper
        || type == GodotWallpaper);
}
/*!
    \brief Returns true of the given type is a isVideo.
*/
bool Util::isVideo(const ScreenPlay::ContentTypes::InstalledType type) const
{
    using namespace ScreenPlay;
    using enum ContentTypes::InstalledType;
    return (type == VideoWallpaper
        || type == GifWallpaper);
}

/*!
    \brief HTML video fillModes to be used in the QWebEngine video player.
           See https://developer.mozilla.org/en-US/docs/Web/CSS/object-fit
*/
QStringList Util::getAvailableFillModes() const
{
    return { "stretch", "fill", "contain", "cover", "scale-down" };
}

/*!
    \brief Checks if the wallpaper type is Qt-based (Video, QML, HTML, GIF, Website)
    \param type The InstalledType to check
    \return true if the wallpaper is Qt-based, false otherwise
*/
bool Util::isQtBasedWallpaper(const ScreenPlay::ContentTypes::InstalledType type) const
{
    using IT = ScreenPlay::ContentTypes::InstalledType;
    return type == IT::VideoWallpaper || type == IT::QMLWallpaper || type == IT::HTMLWallpaper || type == IT::GifWallpaper || type == IT::WebsiteWallpaper;
}

/*!
    \brief Flattens a hierarchical property structure into a single-level object.

    Takes a JSON object containing categorized properties and returns a new JSON object
    where all properties are at the root level, removing the category hierarchy.

    For example, transforms:
    \code
    {
        "Emitter": {
            "emitRate": "25.00",
            "endSize": "18.00"
        },
        "ImageParticle": {
            "imgOpacity": "1.00"
        }
    }
    \endcode

    Into:
    \code
    {
        "emitRate": "25.00",
        "endSize": "18.00",
        "imgOpacity": "1.00"
    }
    \endcode

    \param properties The hierarchical JSON object containing categorized properties
    \return A flattened QJsonObject with all properties at the root level
*/
QJsonObject Util::flattenProperties(const QJsonObject& properties)
{
    QJsonObject flattened;

    // Iterate through each category
    for (auto categoryIt = properties.begin(); categoryIt != properties.end(); ++categoryIt) {
        const QJsonObject categoryObj = categoryIt.value().toObject();

        // Iterate through properties in this category
        for (auto propIt = categoryObj.begin(); propIt != categoryObj.end(); ++propIt) {
            // Add each property directly to the root level
            flattened.insert(propIt.key(), propIt.value());
        }
    }

    return flattened;
}

/*!
    \brief Checks if two wallpaper types share the same runtime environment
    \param type1 First InstalledType to compare
    \param type2 Second InstalledType to compare
    \return true if both wallpapers use the same runtime, false otherwise
*/
bool Util::isSameWallpaperRuntime(
    const ScreenPlay::ContentTypes::InstalledType type1,
    const ScreenPlay::ContentTypes::InstalledType type2) const
{
    if (!isWallpaper(type1) || !isWallpaper(type2)) {
        return false;
    }

    // If either type is Unknown, they're not compatible
    if (type1 == ScreenPlay::ContentTypes::InstalledType::Unknown || type2 == ScreenPlay::ContentTypes::InstalledType::Unknown) {
        return false;
    }

    // Godot wallpapers are handled separately by GodotHandler
    using IT = ScreenPlay::ContentTypes::InstalledType;
    if ((type1 == IT::GodotWallpaper) && (type2 == IT::GodotWallpaper)) {
        return true;
    }

    // Qt-based wallpapers can switch between each other
    if ((type1 == IT::GodotWallpaper) || (type2 == IT::GodotWallpaper)) {
        return false; // No mixing between Qt and Godot
    }

    return (isQtBasedWallpaper(type1) && isQtBasedWallpaper(type2));
}

/*!
  \brief parseIntList parses a list of string separated with a comma
        "{1,2,3}". IMPORTANT: No trailing comma!
 */
std::optional<QVector<int>> Util::parseStringToIntegerList(const QString& string) const
{
    if (string.isEmpty())
        return { };

    if (!(string.startsWith("{") && string.endsWith("}")))
        return { };

    QVector<int> list;
    QString clean = string;
    clean = clean.replace("{", "");
    clean = clean.replace("}", "");
    QStringList stringList = clean.split(",");
    for (const auto& item : stringList) {
        bool ok = false;
        int val = item.toInt(&ok);
        if (!ok) {
            qFatal("Could not parse item to Integer!");
        } else {
            list.append(val);
        }
    }

    return list;
}

float Util::roundDecimalPlaces(const float number) const
{
    float big = number * 100.0;
    return std::ceil(big * 0.01);
}

/*!
  \brief Copies the given string to the clipboard.
*/
void Util::copyToClipboard(const QString& text) const
{
    auto* clipboard = QGuiApplication::clipboard();
    clipboard->setText(text);
}

/*!
  \brief Opens a native folder window on the given path. Windows and Mac only for now!
*/
void Util::openFolderInExplorer(const QString& url) const
{
    const QString path = QUrl::fromUserInput(url).toLocalFile();

    // QDesktopServices can hang on Windows
    if (QSysInfo::productType() == "windows") {
        QProcess explorer;
        explorer.setProgram("explorer.exe");
        // When we have space in the path like
        // C:\Program Files (x86)\Steam\...
        // we cannot set the path as an argument. But we can set the working it
        // to the wanted path and open the current path via the dot.
        explorer.setWorkingDirectory(QDir::toNativeSeparators(path));
        explorer.setArguments({ "." });
        explorer.startDetached();
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

/*!
  \brief Loads all content of the legal folder in the qrc into a property string of this class.
  allLicenseLoaded is emited when loading is finished.
*/
void Util::requestAllLicenses()
{
    if (m_requestAllLicensesFuture.isRunning())
        return;

    m_requestAllLicensesFuture = QtConcurrent::run([this]() {
        QString tmp;
        QFile file;
        QTextStream out(&file);

        file.setFileName(":/qt/qml/ScreenPlay/legal/Font Awesome Free License.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open Font Awesome Free License.txt";
            return;
        }
        tmp += out.readAll();
        file.close();

        file.setFileName(":/qt/qml/ScreenPlay/legal/gpl-3.0.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open gpl-3.0.txt";
            return;
        }
        tmp += out.readAll();
        file.close();

        file.setFileName(":/qt/qml/ScreenPlay/legal/gpl-3.0.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open gpl-3.0.txt (second occurrence)";
            return;
        }
        tmp += out.readAll();
        file.close();

        file.setFileName(":/qt/qml/ScreenPlay/legal/OFL.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open OFL.txt";
            return;
        }
        tmp += out.readAll();
        file.close();

        file.setFileName(":/qt/qml/ScreenPlay/legal/OpenSSL.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open OpenSSL.txt";
            return;
        }
        tmp += out.readAll();
        file.close();

        file.setFileName(":/qt/qml/ScreenPlay/legal/Qt LGPLv3.txt");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qCWarning(coreUtil) << "Could not open Qt LGPLv3.txt";
            return;
        }
        tmp += out.readAll();
        file.close();

        emit this->allLicenseLoaded(tmp);
    });
}

/*!
  \brief Loads all dataprotection of the legal folder in the qrc into a property string of this class.
  allDataProtectionLoaded is emited when loading is finished.
*/
void Util::requestDataProtection()
{
    QString tmp;
    QFile file;
    QTextStream out(&file);

    file.setFileName(":/qt/qml/ScreenPlay/legal/DataProtection.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qCWarning(coreUtil) << "Could not open DataProtection.txt";
        return;
    }
    tmp += out.readAll();
    file.close();

    emit this->allDataProtectionLoaded(tmp);
}

bool Util::fileExists(const QString& filePath) const
{
    const QFileInfo file(toLocal(filePath));
    return file.isFile();
}

float Util::calculateRelativePosition(const QTime& endTime) const
{
    QTime startTime(0, 0, 0); // Start of the day
    QTime maxTime(23, 59, 59); // End of the day range

    // Total number of seconds from startTime to maxTime
    int totalSeconds = startTime.secsTo(maxTime);

    // Seconds from startTime to the given endTime
    int endTimeSeconds = startTime.secsTo(endTime);

    // Calculate the relative position
    float relativePosition = static_cast<float>(endTimeSeconds) / totalSeconds;

    // Round to four decimal places
    return qRound(relativePosition * 10000.0) / 10000.0;
}

/*!
  \brief Converts a range from 0.0f - 1.0f to 00:00:00 0 23:59:59
*/
QString Util::getTimeString(double relativeLinePosition)
{
    if (relativeLinePosition == 1.0) {
        // We overwrite the endTime here
        return "23:59:59";
    }
    const double totalHours = relativeLinePosition * 24;
    int hours = static_cast<int>(std::floor(totalHours)); // Gets the whole hour part
    double fractionalHours = totalHours - hours;
    int minutes = static_cast<int>(std::floor(fractionalHours * 60)); // Calculates the minutes
    double fractionalMinutes = fractionalHours * 60 - minutes;
    int seconds = static_cast<int>(std::round(fractionalMinutes * 60)); // Calculates the seconds

    // Adjust minutes and seconds if seconds rolled over to 60
    if (seconds == 60) {
        seconds = 0;
        minutes += 1;
    }

    // Adjust hours and minutes if minutes rolled over to 60
    if (minutes == 60) {
        minutes = 0;
        hours += 1;
    }

    // Ensure hours wrap correctly at 24
    if (hours == 24) {
        hours = 0;
    }

    // Format the output to "HH:MM:SS"
    return QString("%1:%2:%3").arg(hours, 2, 10, QChar('0')).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
}

/*!
  \brief Takes reference to \a obj. If the copy of the thumbnail is successful,
  it adds the corresponding settings entry to the json object reference.
*/
bool Util::copyPreviewThumbnail(QJsonObject& obj, const QString& previewThumbnail, const QString& destination)
{
    const QUrl previewThumbnailUrl { previewThumbnail };
    const QFileInfo previewImageFile(previewThumbnailUrl.toString());
    const QString destinationFilePath = destination + "/" + previewImageFile.fileName();

    if (!previewThumbnail.isEmpty()) {
        if (!QFile::copy(previewThumbnailUrl.toLocalFile(), destinationFilePath)) {
            qCDebug(coreUtil) << "Could not copy" << previewThumbnailUrl.toLocalFile() << " to " << destinationFilePath;
            return false;
        }
    }

    obj.insert("previewThumbnail", previewImageFile.fileName());
    obj.insert("preview", previewImageFile.fileName());

    return true;
}

/*!
  \brief Copies a directory recursively from source to target.
*/
bool Util::copyRecursively(const QString& sourcePath, const QString& targetPath)
{
    QDir sourceDir(sourcePath);
    QDir targetDir(targetPath);

    if (!sourceDir.exists()) {
        qCWarning(coreUtil) << "Source directory does not exist:" << sourcePath;
        return false;
    }

    if (!targetDir.exists()) {
        if (!targetDir.mkpath(targetPath)) {
            qCWarning(coreUtil) << "Could not create target directory:" << targetPath;
            return false;
        }
    }

    // Get all files and directories
    const QStringList entries = sourceDir.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);

    for (const QString& entry : entries) {
        const QString sourceEntryPath = sourceDir.absoluteFilePath(entry);
        const QString targetEntryPath = targetDir.absoluteFilePath(entry);

        if (QFileInfo(sourceEntryPath).isDir()) {
            // Recursively copy subdirectory
            if (!copyRecursively(sourceEntryPath, targetEntryPath)) {
                return false;
            }
        } else {
            // Copy file
            if (!QFile::copy(sourceEntryPath, targetEntryPath)) {
                qCWarning(coreUtil) << "Could not copy file from" << sourceEntryPath << "to" << targetEntryPath;
                return false;
            }
        }
    }

    return true;
}

}

#include "moc_util.cpp"
