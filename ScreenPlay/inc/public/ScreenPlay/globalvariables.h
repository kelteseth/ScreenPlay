// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include "ScreenPlayCore/globalenums.h"
#include "ScreenPlayCore/licensemanager.h"
#include <QObject>
#include <QQmlEngine>
#include <QUrl>

namespace ScreenPlay {

class GlobalVariables : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    Q_PROPERTY(ScreenPlay::ScreenPlayEnums::Version version READ version WRITE setVersion NOTIFY versionChanged FINAL)
    Q_PROPERTY(QUrl localStoragePath READ localStoragePath WRITE setLocalStoragePath NOTIFY localStoragePathChanged FINAL)
    Q_PROPERTY(QUrl steamWorkshopPath READ steamWorkshopPath WRITE setSteamWorkshopPath NOTIFY steamWorkshopPathChanged FINAL)
    Q_PROPERTY(QUrl localSettingsPath READ localSettingsPath WRITE setLocalSettingsPath NOTIFY localSettingsPathChanged FINAL)
    Q_PROPERTY(QUrl wallpaperExecutablePath READ wallpaperExecutablePath WRITE setWallpaperExecutablePath NOTIFY wallpaperExecutablePathChanged FINAL)
    Q_PROPERTY(QUrl widgetExecutablePath READ widgetExecutablePath WRITE setWidgetExecutablePath NOTIFY widgetExecutablePathChanged FINAL)
    Q_PROPERTY(QUrl godotWallpaperExecutablePath READ godotWallpaperExecutablePath WRITE setGodotWallpaperExecutablePath NOTIFY godotWallpaperExecutablePathChanged FINAL)
    Q_PROPERTY(QUrl godotEditorExecutablePath READ godotEditorExecutablePath WRITE setGodotEditorExecutablePath NOTIFY godotEditorExecutablePathChanged FINAL)

public:
    explicit GlobalVariables(QObject* parent = nullptr);

    Q_INVOKABLE bool isBasicVersion() const;
    Q_INVOKABLE bool isStandaloneVersion() const;
    Q_INVOKABLE bool isSteamVersion() const;
    Q_INVOKABLE bool isProVersion() const;
    Q_INVOKABLE bool isUltraVersion() const;
    Q_INVOKABLE bool isProFreeDuringBeta() const;
    Q_INVOKABLE QString getLicenseFilePath() const;
    Q_INVOKABLE QString getLicenseFolderPath() const;
    // Directory of the shipped example content, copied next to the executable
    // (or into the app bundle on macOS) at build/deploy time.
    Q_INVOKABLE QUrl examplesPath() const;

    ScreenPlay::ScreenPlayEnums::Version version() const { return m_version; }
    QUrl localStoragePath() const { return m_localStoragePath; }
    QUrl steamWorkshopPath() const { return m_steamWorkshopPath; }
    QUrl localSettingsPath() const { return m_localSettingsPath; }
    QUrl wallpaperExecutablePath() const { return m_wallpaperExecutablePath; }
    QUrl widgetExecutablePath() const { return m_widgetExecutablePath; }
    QUrl godotWallpaperExecutablePath() const { return m_godotWallpaperExecutablePath; }
    QUrl godotEditorExecutablePath() const { return m_godotEditorExecutablePath; }

signals:
    void versionChanged(ScreenPlay::ScreenPlayEnums::Version version);
    void localStoragePathChanged(QUrl localStoragePath);
    void steamWorkshopPathChanged(QUrl steamWorkshopPath);
    void localSettingsPathChanged(QUrl localSettingsPath);
    void wallpaperExecutablePathChanged(QUrl wallpaperExecutablePath);
    void widgetExecutablePathChanged(QUrl widgetExecutablePath);
    void godotWallpaperExecutablePathChanged(QUrl godotWallpaperExecutablePath);
    void godotEditorExecutablePathChanged(QUrl godotEditorExecutablePath);

public slots:
    void setVersion(ScreenPlay::ScreenPlayEnums::Version version);
    void setLocalStoragePath(QUrl localStoragePath);
    void setSteamWorkshopPath(QUrl steamWorkshopPath);
    void setLocalSettingsPath(QUrl localSettingsPath);
    void setWallpaperExecutablePath(QUrl wallpaperExecutablePath);
    void setWidgetExecutablePath(QUrl widgetExecutablePath);
    void setGodotWallpaperExecutablePath(QUrl godotWallpaperExecutablePath);
    void setGodotEditorExecutablePath(QUrl godotEditorExecutablePath);

    // Set when the manager itself runs under chuck (--tester-port), so the
    // widget and wallpaper processes it starts get a tester server too.
    bool childTesterEnabled() const { return m_childTesterEnabled; }
    void setChildTesterEnabled(bool enabled) { m_childTesterEnabled = enabled; }

public:
    /*!
      \brief We need to check if there was an error in the Wallpaper/Widgets.
             For this we ping it every 3s.
     */
    static const int contentPingAliveIntervalMS = 3000;

private:
    QUrl m_localStoragePath;
    QUrl m_steamWorkshopPath;
    QUrl m_localSettingsPath;
    QUrl m_wallpaperExecutablePath;
    QUrl m_widgetExecutablePath;
    QUrl m_godotWallpaperExecutablePath;
    QUrl m_godotEditorExecutablePath;
    ScreenPlayEnums::Version m_version = ScreenPlayEnums::Version::OpenSourceStandalone;
    LicenseManager m_licenseManager;
    bool m_childTesterEnabled = false;
};
}
