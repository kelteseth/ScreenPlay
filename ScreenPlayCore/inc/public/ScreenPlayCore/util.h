// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaEnum>
#include <QMetaType>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QProcess>
#include <QQmlEngine>
#include <QScopeGuard>
#include <QString>
#include <QTextStream>
#include <QVersionNumber>
#include <QtConcurrent/QtConcurrent>
#include <QtGlobal>
#include <optional>

#include "ScreenPlayCore/contenttypes.h"
#include "qcorotask.h"
#include "qml/qcoroqml.h"
#include "qml/qcoroqmltask.h"

namespace ScreenPlay {

template <typename T>
T QStringToEnum(const QString& key, const T defaultValue)
{
    auto metaEnum = QMetaEnum::fromType<T>();

    bool ok = false;
    T wantedEnum = static_cast<T>(metaEnum.keyToValue(key.toUtf8(), &ok));

    if (ok) {
        return wantedEnum;
    } else {
        qWarning() << "Unable to convert QStringToEnum. Key: " << key;
    }

    return defaultValue;
}

/*!
    \brief Converts a QVariant to an enum value.

    Handles both integer enum values (from QML enum properties) and
    string enum names. When QML passes an enum like Godot.Fps.Fps60,
    it arrives as an integer. When passed as a string "Fps60", it's
    converted via the meta enum system.
*/
template <typename T>
T QVariantToEnum(const QVariant& value, const T defaultValue)
{
    // If the variant can be converted to int, treat it as enum value directly
    if (value.canConvert<int>()) {
        bool ok = false;
        int intValue = value.toInt(&ok);
        if (ok) {
            auto metaEnum = QMetaEnum::fromType<T>();
            // Validate that the int value is within the enum range
            if (metaEnum.valueToKey(intValue) != nullptr) {
                return static_cast<T>(intValue);
            }
        }
    }

    // Fall back to string-based conversion
    return QStringToEnum<T>(value.toString(), defaultValue);
}

/*!
    \brief Converts an enum integer value to its string key name.

    Used when sending enum values over IPC where the receiver expects
    string enum names (e.g., "Fps60" instead of 5).
*/
template <typename T>
QString enumToString(const T enumValue)
{
    auto metaEnum = QMetaEnum::fromType<T>();
    const char* key = metaEnum.valueToKey(static_cast<int>(enumValue));
    return key ? QString::fromUtf8(key) : QString();
}

/*!
    \brief Converts a QVariant containing an enum int to its string key name.

    If the variant contains an integer that maps to a valid enum key,
    returns the key name. Otherwise returns the variant as string.
*/
template <typename T>
QString variantEnumToString(const QVariant& value)
{
    if (value.canConvert<int>()) {
        bool ok = false;
        int intValue = value.toInt(&ok);
        if (ok) {
            auto metaEnum = QMetaEnum::fromType<T>();
            const char* key = metaEnum.valueToKey(intValue);
            if (key) {
                return QString::fromUtf8(key);
            }
        }
    }
    return value.toString();
}

class GodotExport : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
public:
    enum class Result {
        Failed,
        Ok,
    };
    Q_ENUM(Result)
};

class Result {
    Q_GADGET
    Q_PROPERTY(bool success READ success WRITE setSuccess)
    Q_PROPERTY(QVariant status READ status WRITE setStatus)
    Q_PROPERTY(QString message READ message WRITE setMessage)

public:
    explicit Result() { }
    explicit Result(bool success, const QVariant& status = { }, const QString& message = "")
    {
        m_success = success;
        m_status = status;
        m_message = message;
    }
    bool success() const { return m_success; }
    void setSuccess(bool success) { m_success = success; }
    QString message() const { return m_message; }
    void setMessage(const QString& message) { m_message = message; }
    QVariant status() const { return m_status; }
    void setStatus(const QVariant& status) { m_status = status; }
    Q_INVOKABLE QString toString()
    {
        QString result;

        if (m_success) {
            result += "✅ Success";
        } else {
            result += "❌ Failure";
        }

        if (!m_status.isNull() && m_status.isValid()) {
            result += " | Status: " + m_status.toString();
        }

        if (!m_message.isEmpty()) {
            result += " | Message: " + m_message;
        }

        return result;
    }

private:
    bool m_success = true;
    QString m_message;
    QVariant m_status;
};

class Util : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    explicit Util(QObject* parent = nullptr);

    QJsonArray fillArray(const QVector<QString>& items);
    ScreenPlay::ContentTypes::SearchType getSearchTypeFromInstalledType(const ScreenPlay::ContentTypes::InstalledType type);
    std::optional<ScreenPlay::ContentTypes::InstalledType> getInstalledTypeFromString(const QString& type);
    std::optional<ScreenPlay::Video::VideoCodec> getVideoCodecFromString(const QString& type);
    std::optional<QJsonObject> parseQByteArrayToQJsonObject(const QByteArray& byteArray);
    std::optional<QJsonObject> openJsonFileToObject(const QString& path) const;
    std::optional<QString> openJsonFileToString(const QString& path) const;
    std::optional<QVersionNumber> getVersionNumberFromString(const QString& str);
    bool writeJsonObjectToFile(const QString& absoluteFilePath, const QJsonObject& object, bool truncate = true);
    bool writeSettings(const QJsonObject& obj, const QString& absolutePath);
    bool writeFile(const QString& text, const QString& absolutePath);
    bool writeFileFromQrc(const QString& qrcPath, const QString& absolutePath);
    bool copyPreviewThumbnail(QJsonObject& obj, const QString& previewThumbnail, const QString& destination);
    QString toString(const QStringList& list) const;
    QString toString(const QJsonObject& obj, int indent = 0);

    std::optional<QVector<int>> parseStringToIntegerList(const QString& string) const;
    float roundDecimalPlaces(const float number) const;
    Q_INVOKABLE QString generateRandomString(quint32 length = 32);
    QString executableAppEnding();
    QString executableBinEnding();
    static bool isFFmpegBundled();
    static QString ffmpegExecutable();
    static QString ffprobeExecutable();
    static QString bundledExampleContentPath();
    static void loadBundledFonts();
    static QString settingsFilePath();
    QStringList getAvailableWallpaper() const;
    QStringList getAvailableWidgets() const;
    QStringList getAvailableTypes() const;
    QStringList getAvailableFillModes() const;

    bool isQtBasedWallpaper(const ScreenPlay::ContentTypes::InstalledType type) const;
    bool isSameWallpaperRuntime(
        const ScreenPlay::ContentTypes::InstalledType type1,
        const ScreenPlay::ContentTypes::InstalledType type2) const;
    QJsonObject flattenProperties(const QJsonObject& properties);

    // QML callable functions
    Q_INVOKABLE QString toLocal(const QString& urlString) const;
    Q_INVOKABLE QString toLocal(const QUrl& url) const;
    // Reads the project.json in the given content folder into a map (title,
    // description, file, tags, ...). Empty map if it cannot be read.
    Q_INVOKABLE QVariantMap readProjectJson(const QUrl& projectFolder) const;
    // Merges the given fields into the project.json in the given content folder,
    // preserving all other fields. Returns true on success.
    Q_INVOKABLE bool writeProjectJson(const QUrl& projectFolder, const QVariantMap& fields);
    Q_INVOKABLE QString projectRelativePath(const QUrl& projectFolder, const QUrl& file) const;
    Q_INVOKABLE int projectFpsLimit(const QString& projectFolder) const;
    Q_INVOKABLE int effectiveFpsLimit(int wallpaperFpsLimit, int globalFpsLimit, int projectFpsLimit) const;
    // Copies an image file into the given content folder as preview.png,
    // replacing any existing one. Returns true on success.
    Q_INVOKABLE bool setPreviewImage(const QUrl& sourceImage, const QUrl& projectFolder);

    Q_INVOKABLE bool isWallpaper(const ScreenPlay::ContentTypes::InstalledType type) const;
    Q_INVOKABLE bool isWidget(const ScreenPlay::ContentTypes::InstalledType type) const;
    Q_INVOKABLE bool isScene(const ScreenPlay::ContentTypes::InstalledType type) const;
    Q_INVOKABLE bool isVideo(const ScreenPlay::ContentTypes::InstalledType type) const;

    Q_INVOKABLE void copyToClipboard(const QString& text) const;
    Q_INVOKABLE void openFolderInExplorer(const QString& url) const;
    Q_INVOKABLE void requestAllLicenses();
    Q_INVOKABLE void requestDataProtection();
    Q_INVOKABLE bool fileExists(const QString& filePath) const;
    Q_INVOKABLE float calculateRelativePosition(const QTime& endTime) const;

    Q_INVOKABLE QString getTimeString(double relativeLinePosition);
    Q_INVOKABLE bool copyRecursively(const QString& sourcePath, const QString& targetPath);

signals:
    void extractionProgressChanged(QString file, int proc, int total, qint64 br, qint64 bt);
    void extractionFinished();
    void compressionProgressChanged(QString file, int proc, int total, qint64 br, qint64 bt);
    void compressionFinished();

    void allLicenseLoaded(QString licensesText);
    void allDataProtectionLoaded(QString dataProtectionText);

private:
    QFuture<void> m_requestAllLicensesFuture;
};
}
