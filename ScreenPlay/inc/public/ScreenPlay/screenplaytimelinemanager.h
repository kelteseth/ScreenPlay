// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QTimer>
#include <memory>

#include "ScreenPlay/monitorlistmodel.h"
#include "ScreenPlay/wallpapertimelinesection.h"
#include "ScreenPlayCore/util.h"

namespace ScreenPlay {

class ScreenPlayTimelineManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(int selectedTimelineIndex READ selectedTimelineIndex WRITE setSelectedTimelineIndex NOTIFY selectedTimelineIndexChanged FINAL)
    Q_PROPERTY(int activeTimelineIndex READ activeTimelineIndex WRITE setActiveTimelineIndex NOTIFY activeTimelineIndexChanged FINAL)
    Q_PROPERTY(int timelineSectionCount READ timelineSectionCount NOTIFY timelineSectionCountChanged FINAL)

public:
    enum class TimelineManagerError {
        None,
        InvalidTimeFormat,
        TimelineSectionInitFailed,
        MissingRequiredFields,
        InvalidConfiguration
    };

    explicit ScreenPlayTimelineManager(QObject* parent = nullptr);

    std::expected<bool, ScreenPlayTimelineManager::TimelineManagerError> addTimelineFromSettings(const QJsonObject& timelineObj);
    bool moveTimelineAt(const int index, const QString identifier, const float relativeLinePosition, QString positionTimeString);
    bool addTimelineAt(const int index, const float reltiaveLinePosition, QString identifier);
    // identifier guards against stale QML indices: a remove can suspend for
    // seconds while wallpapers shut down, during which the section order may
    // change. An empty identifier skips the check (internal callers).
    QCoro::Task<Result> removeTimelineAt(const int index, const QString identifier = QString());

    QCoro::Task<void> startup();
    std::shared_ptr<WallpaperTimelineSection> findActiveWallpaperTimelineSection();
    std::shared_ptr<WallpaperTimelineSection> findTimelineSection(
        const int timelineIndex,
        const QString sectionIdentifier);
    QCoro::Task<Result> removeAllTimlineSections();
    QCoro::Task<Result> removeAllWallpaperFromActiveTimlineSections();
    QCoro::Task<Result> removeWallpaperAt(
        const int timelineIndex,
        const QString sectionIdentifier,
        const int monitorIndex);
    QCoro::Task<Result> setWallpaperAtMonitorTimelineIndex(
        WallpaperData wallpaperData,
        const int timelineIndex,
        const QString& sectionIdentifier,
        const QVector<int> monitorIndex);
    QCoro::Task<Result> setValueAtMonitorTimelineIndex(
        const int monitorIndex,
        const int timelineIndex,
        const QString sectionIdentifier,
        const QString& key,
        const QVariant& value,
        const QString& category);
    QJsonArray timelineSections();
    QJsonArray timelineWallpaperList();
    QJsonArray runningWallpapers() const;
    void setWallpaperFrameStats(const bool visible);
    void setWallpaperFpsLimit(const int fps);

    QCoro::Task<Result> activateTimeline(const int timelineIndex, const QString timelineIdentifier);
    QCoro::Task<Result> stopTimelineAndClearWallpaperData(const int timelineIndex, const QString timelineIdentifier, const bool disableTimeline = true);
    QCoro::Task<Result> stopWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex);
    QCoro::Task<Result> removeWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex);
    QCoro::Task<Result> startWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex);
    QCoro::Task<Result> startWallpaper(std::shared_ptr<ScreenPlayWallpaper> screenPlayWallpaper);

    void setGlobalVariables(const std::shared_ptr<GlobalVariables>& globalVariables);
    void setSettings(const std::shared_ptr<Settings>& settings);
    void setMonitorListModel(const std::shared_ptr<MonitorListModel>& monitorListModel);
    int selectedTimelineIndex() const;
    int activeTimelineIndex() const;
    int timelineSectionCount() const { return m_wallpaperTimelineSectionsList.size(); }
    void printTimelines() const;
    void validateTimelineSections() const;
    bool repairTimelineSections();
    void sortAndUpdateIndices();
    const std::vector<WallpaperData> wallpaperData() const;

    static QString timelineManagerErrorToString(TimelineManagerError error);

public slots:
    void setSelectedTimelineIndex(int selectedTimelineIndex);
    void updateMonitorListModelData(const int selectedTimelineIndex);

private slots:
    QCoro::Task<void> checkActiveWallpaperTimeline();
    void setActiveTimelineIndex(int activeTimelineIndex);
    void handleWallpaperRestartFailed(const QString& appID, const QString& message);

signals:
    void requestSaveProfiles();
    void activeWallpaperCountChanged(const int count);
    void selectedTimelineIndexChanged(int selectedTimelineIndex);
    void activeTimelineIndexChanged(int activeTimelineIndex);
    void timelineSectionCountChanged(int count);
    void wallpaperRestartFailed(const QString& appID, const QString& message);
    void notifyUiReloadTimelinePreviewImage();
    // Forwarded from every section so ScreenPlayManager can register the
    // wallpaper in its appID handshake registry.
    void wallpaperAdded(ScreenPlayExternalProcess* link);

private:
    QCoro::Task<Result> setWallpaperAtActiveMonitorTimelineIndex(
        WallpaperData wallpaperData,
        const int timelineIndex,
        const QString& sectionIdentifier,
        const QVector<int> monitorIndex);
    QCoro::Task<Result> setWallpaperAtInactiveMonitorTimelineIndex(
        WallpaperData wallpaperData,
        const int timelineIndex,
        const QString& sectionIdentifier,
        const QVector<int> monitorIndex);
    std::shared_ptr<WallpaperTimelineSection> findTimelineSectionForCurrentTime();

    std::optional<std::shared_ptr<WallpaperTimelineSection>> wallpaperSection(
        const int timelineIndex,
        const QString& sectionIdentifier);
    std::optional<std::shared_ptr<ScreenPlayWallpaper>> screenPlayWallpaperAt(
        const int timelineIndex,
        const QString timelineIdentifier,
        const QVector<int> monitorIndex);
    QCoro::Task<Result> startAllWallpaperAtTimelineIndex(const int timelineIndex);
    QCoro::Task<Result> startSectionWallpapers(std::shared_ptr<WallpaperTimelineSection> timelineSection);
    void setMonitorModelAppState(const QVector<int>& monitors, const ScreenPlayEnums::AppState state);
    void clearMonitorModelEntries(const QVector<int>& monitors);
    void dropWallpaperFromSection(const std::shared_ptr<WallpaperTimelineSection>& section, const int monitorIndex, const QString& reason);

    // Nesting-safe suspension of the periodic timeline check. Multiple
    // coroutines can overlap (each QML call suspends mid-operation); a plain
    // stop()/start() pair lets the first finisher restart the timer while
    // another operation is still mid-mutation.
    void suspendContentTimer();
    void resumeContentTimer();

private:
    QVector<std::shared_ptr<WallpaperTimelineSection>> m_wallpaperTimelineSectionsList;
    std::shared_ptr<MonitorListModel> m_monitorListModel;

    // We use a 24 hour system
    const QString m_timelineTimeFormat = "hh:mm:ss";
    mutable QString m_lastPrintedTimelines;
    QTimer m_contentTimer;
    int m_contentTimerSuspendCount { 0 };
    std::shared_ptr<GlobalVariables> m_globalVariables;
    std::shared_ptr<Settings> m_settings;
    int m_selectedTimelineIndex { 0 };
    int m_activeTimelineIndex { -1 };
    Util m_util;
};
}
