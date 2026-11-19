// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QLocale>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QTranslator>
#include <QVariant>
#include <QVersionNumber>

#include "ScreenPlay/globalvariables.h"
#include "ScreenPlayCore/contenttypes.h"
#include "ScreenPlayCore/globalenums.h"
#include <memory>

namespace ScreenPlay {
class ActiveProfile;

class Settings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

    Q_PROPERTY(bool anonymousTelemetry READ anonymousTelemetry WRITE setAnonymousTelemetry NOTIFY anonymousTelemetryChanged FINAL)
    Q_PROPERTY(bool verboseLogging READ verboseLogging WRITE setVerboseLogging NOTIFY verboseLoggingChanged FINAL)
    Q_PROPERTY(bool silentStart READ silentStart WRITE setSilentStart NOTIFY silentStartChanged FINAL)
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY autostartChanged FINAL)
    Q_PROPERTY(bool highPriorityStart READ highPriorityStart WRITE setHighPriorityStart NOTIFY highPriorityStartChanged FINAL)
    Q_PROPERTY(bool checkWallpaperVisible READ checkWallpaperVisible WRITE setCheckWallpaperVisible NOTIFY checkWallpaperVisibleChanged FINAL)
    Q_PROPERTY(bool macReapplySpaces READ macReapplySpaces WRITE setMacReapplySpaces NOTIFY macReapplySpacesChanged FINAL)
    Q_PROPERTY(bool startWallpaperMuted READ startWallpaperMuted WRITE setStartWallpaperMuted NOTIFY startWallpaperMutedChanged FINAL)
    Q_PROPERTY(bool alwaysMinimize READ alwaysMinimize WRITE setAlwaysMinimize NOTIFY alwaysMinimizeChanged FINAL)
    Q_PROPERTY(bool includeUserContent READ includeUserContent WRITE setIncludeUserContent NOTIFY includeUserContentChanged FINAL)
    Q_PROPERTY(bool includeSteamContent READ includeSteamContent WRITE setIncludeSteamContent NOTIFY includeSteamContentChanged FINAL)
    Q_PROPERTY(bool includeExampleContent READ includeExampleContent WRITE setIncludeExampleContent NOTIFY includeExampleContentChanged FINAL)
    Q_PROPERTY(bool isDeployVersion READ isDeployVersion NOTIFY isDeployVersionChanged FINAL)

    Q_PROPERTY(ScreenPlay::Video::FillMode videoFillMode READ videoFillMode WRITE setVideoFillMode NOTIFY videoFillModeChanged)
    Q_PROPERTY(ScreenPlay::Settings::DesktopEnvironment desktopEnvironment READ desktopEnvironment WRITE setDesktopEnvironment NOTIFY desktopEnvironmentChanged FINAL)
    Q_PROPERTY(ScreenPlay::Settings::Language language READ language WRITE setLanguage NOTIFY languageChanged FINAL)
    Q_PROPERTY(ScreenPlay::Settings::Theme theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
    Q_PROPERTY(ScreenPlay::Godot::Fps godotFps READ godotFps WRITE setGodotFps NOTIFY godotFpsChanged FINAL)
    Q_PROPERTY(float godot3DScale READ godot3DScale WRITE setGodot3DScale NOTIFY godot3DScaleChanged FINAL)
    Q_PROPERTY(ScreenPlay::Godot::ScaleMode3D godot3DScaleMode READ godot3DScaleMode WRITE setGodot3DScaleMode NOTIFY godot3DScaleModeChanged FINAL)
    Q_PROPERTY(ScreenPlay::Godot::RenderingDriver godotRenderingDriver READ godotRenderingDriver WRITE setGodotRenderingDriver NOTIFY godotRenderingDriverChanged FINAL)
    Q_PROPERTY(ScreenPlay::ScreenPlayEnums::GraphicsApi graphicsApi READ graphicsApi WRITE setGraphicsApi NOTIFY graphicsApiChanged FINAL)
    Q_PROPERTY(int wallpaperFpsLimit READ wallpaperFpsLimit WRITE setWallpaperFpsLimit NOTIFY wallpaperFpsLimitChanged FINAL)
    Q_PROPERTY(int widgetCornerRadius READ widgetCornerRadius WRITE setWidgetCornerRadius NOTIFY widgetCornerRadiusChanged FINAL)
    Q_PROPERTY(ScreenPlay::Settings::Theme widgetTheme READ widgetTheme WRITE setWidgetTheme NOTIFY widgetThemeChanged FINAL)

    Q_PROPERTY(QString buildInfos READ buildInfos WRITE setBuildInfos NOTIFY buildInfosChanged FINAL)
    Q_PROPERTY(QString font READ font WRITE setFont NOTIFY fontChanged FINAL)

public:
    explicit Settings(
        const std::shared_ptr<GlobalVariables>& globalVariables,
        QObject* parent = nullptr);

    enum class DesktopEnvironment {
        Unknown,
        OSX,
        Windows,
        Wayland,
        Cinnamon,
        Enlightenment,
        Gnome,
        KDE,
        Lxde,
        Lxqt,
        Mate,
        Unity,
        XFCE,
    };
    Q_ENUM(DesktopEnvironment)

    enum class Language {
        En_US,
        De_DE,
        Pl_PL,
        It_IT,
        Ru_RU,
        Fr_FR,
        Es_ES,
        Ko_KR,
        Vi_VN,
        Pt_BR,
        Zh_CN,
        Tr_TR,
        Nl_NL,
        Ja_JP,
        Zh_TW,
        Uk_UA,
        Es_419,
        Cs_CZ,
        Pt_PT,
        Id_ID,
        Sv_SE,
        Da_DK,
        Nb_NO,
        Fi_FI,
        Hu_HU,
        Ro_RO,
        El_GR,
        Bg_BG,
        Th_TH,
    };
    Q_ENUM(Language)

    enum class Theme {
        System,
        Dark,
        Light
    };
    Q_ENUM(Theme)

    bool autostart() const { return m_autostart; }
    bool highPriorityStart() const { return m_highPriorityStart; }
    bool silentStart() const { return m_silentStart; }
    bool anonymousTelemetry() const { return m_anonymousTelemetry; }
    bool verboseLogging() const { return m_verboseLogging; }
    bool checkWallpaperVisible() const { return m_checkWallpaperVisible; }
    bool macReapplySpaces() const { return m_macReapplySpaces; }
    ScreenPlay::Video::FillMode videoFillMode() const { return m_videoFillMode; }
    ScreenPlay::Settings::Language language() const { return m_language; }
    QString font() const { return m_font; }
    ScreenPlay::Settings::Theme theme() const { return m_theme; }
    ScreenPlay::Godot::Fps godotFps() const { return m_godotFps; }
    float godot3DScale() const { return m_godot3DScale; }
    ScreenPlay::Godot::ScaleMode3D godot3DScaleMode() const { return m_godot3DScaleMode; }
    ScreenPlay::Godot::RenderingDriver godotRenderingDriver() const { return m_godotRenderingDriver; }
    ScreenPlay::ScreenPlayEnums::GraphicsApi graphicsApi() const { return m_graphicsApi; }
    int wallpaperFpsLimit() const { return m_wallpaperFpsLimit; }
    int widgetCornerRadius() const { return m_widgetCornerRadius; }
    ScreenPlay::Settings::Theme widgetTheme() const { return m_widgetTheme; }
    ScreenPlay::Settings::DesktopEnvironment desktopEnvironment() const { return m_desktopEnvironment; }
    const QString& buildInfos() const { return m_buildInfos; }
    bool startWallpaperMuted() const { return m_startWallpaperMuted; }
    bool alwaysMinimize() const { return m_alwaysMinimize; }
    bool includeUserContent() const { return m_includeUserContent; }
    bool includeSteamContent() const { return m_includeSteamContent; }
    bool includeExampleContent() const { return m_includeExampleContent; }
    bool isDeployVersion() const { return m_isDeployVersion; }
    void writeDefaultProfiles();
    bool initSteamInstalledPath();
    bool contentMigrationPending() const { return m_contentMigrationPending; }
    void finishContentMigration();
    Q_INVOKABLE QString typicalSteamWorkshopPath() const;
    Q_INVOKABLE bool clearLogs() const;

    QVersionNumber getProfilesVersion() const;

signals:
    void requestRetranslation();
    void resetInstalledListmodel();
    void autostartChanged(bool autostart);
    void highPriorityStartChanged(bool highPriorityStart);
    void hasWorkshopBannerSeenChanged(bool hasWorkshopBannerSeen);
    void setMainWindowVisible(bool visible);
    void offlineModeChanged(bool offlineMode);
    void silentStartChanged(bool silentStart);
    void anonymousTelemetryChanged(bool anonymousTelemetry);
    void verboseLoggingChanged(bool verboseLogging);
    void checkWallpaperVisibleChanged(bool checkWallpaperVisible);
    void macReapplySpacesChanged(bool macReapplySpaces);
    void videoFillModeChanged(ScreenPlay::Video::FillMode videoFillMode);
    void languageChanged(ScreenPlay::Settings::Language language);
    void fontChanged(QString font);
    void themeChanged(ScreenPlay::Settings::Theme theme);
    void steamVersionChanged(bool steamVersion);
    void desktopEnvironmentChanged(ScreenPlay::Settings::DesktopEnvironment desktopEnvironment);
    void buildInfosChanged(const QString& buildInfos);
    void startWallpaperMutedChanged(bool startWallpaperMuted);
    void godotFpsChanged(ScreenPlay::Godot::Fps godotFps);
    void godot3DScaleChanged(float godot3DScale);
    void godot3DScaleModeChanged(ScreenPlay::Godot::ScaleMode3D godot3DScaleMode);
    void godotRenderingDriverChanged(ScreenPlay::Godot::RenderingDriver godotRenderingDriver);
    void graphicsApiChanged(ScreenPlay::ScreenPlayEnums::GraphicsApi graphicsApi);
    void wallpaperFpsLimitChanged(int wallpaperFpsLimit);
    void widgetCornerRadiusChanged(int widgetCornerRadius);
    void widgetThemeChanged(ScreenPlay::Settings::Theme widgetTheme);
    void alwaysMinimizeChanged(bool alwaysMinimize);
    void includeUserContentChanged(bool includeUserContent);
    void includeSteamContentChanged(bool includeSteamContent);
    void includeExampleContentChanged(bool includeExampleContent);
    void isDeployVersionChanged(bool isDeployVersion);

public slots:
    void setupLanguage();
    void setupProfilesSettings();
    void setupWidgetAndWindowPaths();
    bool retranslateUI();

    QVariant qSetting(const QString& key, const QVariant& defaultValue = { }) const;
    void setqSetting(const QString& key, const QVariant& value);
    void setAutostart(bool autostart);
    void setHighPriorityStart(bool highPriorityStart);
    void setLocalStoragePath(QUrl localStoragePath);
    void setSilentStart(bool silentStart);
    void setAnonymousTelemetry(bool anonymousTelemetry);
    void setVerboseLogging(bool verboseLogging);
    void setCheckWallpaperVisible(bool checkWallpaperVisible);
    void setMacReapplySpaces(bool macReapplySpaces);
    void setVideoFillMode(ScreenPlay::Video::FillMode videoFillMode);
    void setLanguage(ScreenPlay::Settings::Language language);
    void setFont(QString font);
    void setTheme(ScreenPlay::Settings::Theme theme);
    void setDesktopEnvironment(ScreenPlay::Settings::DesktopEnvironment desktopEnvironment);
    void setBuildInfos(const QString& buildInfos);
    void setStartWallpaperMuted(bool startWallpaperMuted);
    void setGodotFps(ScreenPlay::Godot::Fps godotFps);
    void setGodot3DScale(float godot3DScale);
    void setGodot3DScaleMode(ScreenPlay::Godot::ScaleMode3D godot3DScaleMode);
    void setGodotRenderingDriver(ScreenPlay::Godot::RenderingDriver godotRenderingDriver);
    void setGraphicsApi(ScreenPlay::ScreenPlayEnums::GraphicsApi graphicsApi);
    void setWallpaperFpsLimit(int wallpaperFpsLimit);
    void setWidgetCornerRadius(int widgetCornerRadius);
    void setWidgetTheme(ScreenPlay::Settings::Theme widgetTheme);
    void setAlwaysMinimize(bool alwaysMinimize);
    void setIncludeUserContent(bool includeUserContent);
    void setIncludeSteamContent(bool includeSteamContent);
    void setIncludeExampleContent(bool includeExampleContent);
    void setSteamWorkshopPath(QUrl steamWorkshopPath);

private:
    void setupInstalledPath();
    bool loadTranslation(const QLocale& locale);

private:
    QSettings m_qSettings;
    QTranslator m_translator;

    const std::shared_ptr<GlobalVariables>& m_globalVariables;

    bool m_autostart { true };
    bool m_highPriorityStart { false };
    bool m_checkWallpaperVisible { false };
    bool m_macReapplySpaces { false };
    bool m_startWallpaperMuted { false };
    bool m_silentStart { false };
    bool m_anonymousTelemetry { true };
    bool m_verboseLogging { false };
    bool m_alwaysMinimize { false };
    bool m_contentMigrationPending { false };
    bool m_includeUserContent { true };
    bool m_includeSteamContent { true };
    bool m_includeExampleContent { true };
    bool m_isDeployVersion { false };

    ScreenPlay::Video::FillMode m_videoFillMode { ScreenPlay::Video::FillMode::Cover };
    ScreenPlay::Settings::Language m_language { Language::En_US };
    ScreenPlay::Settings::Theme m_theme { Theme::System };
    ScreenPlay::Godot::Fps m_godotFps { Godot::Fps::Fps60 };
    float m_godot3DScale { 1.0f };
    ScreenPlay::Godot::ScaleMode3D m_godot3DScaleMode { Godot::ScaleMode3D::Bilinear };
    ScreenPlay::Godot::RenderingDriver m_godotRenderingDriver { Godot::RenderingDriver::Vulkan };
    ScreenPlay::ScreenPlayEnums::GraphicsApi m_graphicsApi { ScreenPlayEnums::GraphicsApi::Auto };
    int m_wallpaperFpsLimit { 0 };
    int m_widgetCornerRadius { 8 };
    ScreenPlay::Settings::Theme m_widgetTheme { Theme::Dark };
    ScreenPlay::Settings::DesktopEnvironment m_desktopEnvironment { DesktopEnvironment::Unknown };
    QString m_font { "Google Sans Flex" };
    QString m_buildInfos;
    QVersionNumber m_profilesVersion { 2, 0, 0 };
};
}
