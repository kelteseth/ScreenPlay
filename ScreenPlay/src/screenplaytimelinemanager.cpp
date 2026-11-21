#include "ScreenPlay/screenplaytimelinemanager.h"
#include "ScreenPlay/screenplaywallpaper.h"
#include "ScreenPlay/wallpaperdata.h"
#include "ScreenPlayCore/processmanager.h"
#include "ScreenPlayCore/util.h"
#include <QCoro/QCoroSignal>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QString>
#include <QStringList>
#include <QtGlobal>
#include <set>

Q_LOGGING_CATEGORY(screenPlayTimelineManager, "screenplay.timeline.manager")

namespace ScreenPlay {

// Minimum duration of a timeline section in seconds. Splits or drags
// that would produce a shorter section are rejected. Must stay in sync
// with the matching constant used by the QML drag-bound calculation in
// Timeline.qml::updatePositions. Anything shorter than this is too
// narrow to render a meaningful preview thumbnail and produces a sliver
// section that the user can no longer hit-test or distinguish.
constexpr int minSectionSeconds = 300;

/*!
 * \brief Calculates the relative position of a given time within a day.
 *      * This function takes a QTime object representing the end time and calculates its
 * position relative to a fixed start and end time on the same day. The relative position
 * is a normalized value between 0 and 1, rounded to four decimal places.
 *      * \param endTime The time for which to calculate the relative position.
 * \return A float representing the normalized relative position of endTime, rounded to four decimal places.
 */
ScreenPlayTimelineManager::ScreenPlayTimelineManager(
    QObject* parent)
    : QObject { parent }
{
    // Do not start the timer here. This will be done after
    // we have loaded all timeline wallpaper from the config.json
    QObject::connect(&m_contentTimer, &QTimer::timeout, this, &ScreenPlayTimelineManager::checkActiveWallpaperTimeline);
    m_contentTimer.setInterval(250);
}

void ScreenPlayTimelineManager::suspendContentTimer()
{
    ++m_contentTimerSuspendCount;
    m_contentTimer.stop();
}

void ScreenPlayTimelineManager::resumeContentTimer()
{
    if (m_contentTimerSuspendCount > 0)
        --m_contentTimerSuspendCount;
    if (m_contentTimerSuspendCount == 0)
        m_contentTimer.start();
}

void ScreenPlayTimelineManager::setMonitorModelAppState(const QVector<int>& monitors, const ScreenPlayEnums::AppState state)
{
    if (!m_monitorListModel)
        return;
    for (const int monitor : monitors) {
        const QModelIndex modelIndex = m_monitorListModel->index(monitor);
        m_monitorListModel->setData(modelIndex, (int)state, (int)MonitorListModel::MonitorRole::AppState);
    }
}

/*!
  \brief Removes the wallpaper occupying \a monitorIndex from \a section after
         a failed start. Kills any half-started process, resets the monitor
         model, notifies the UI and persists the section without the broken
         wallpaper so it does not return on the next app start.
*/
void ScreenPlayTimelineManager::dropWallpaperFromSection(const std::shared_ptr<WallpaperTimelineSection>& section, const int monitorIndex, const QString& reason)
{
    auto wallpaperOpt = section->screenPlayWallpaperByMonitorIndex(monitorIndex);
    if (!wallpaperOpt.has_value())
        return;
    auto wallpaper = wallpaperOpt.value();
    wallpaper->terminate();
    const QString appID = wallpaper->appID();
    const QVector<int> monitors = wallpaper->monitors();
    std::erase_if(section->wallpaperList, [&appID](const std::shared_ptr<ScreenPlayWallpaper>& wp) {
        return wp->appID() == appID;
    });
    clearMonitorModelEntries(monitors);
    section->updateActiveWallpaperCounter();
    emit wallpaperRestartFailed(appID, QString("Wallpaper could not be started and was removed: %1").arg(reason));
    emit requestSaveProfiles();
}

void ScreenPlayTimelineManager::clearMonitorModelEntries(const QVector<int>& monitors)
{
    if (!m_monitorListModel)
        return;
    using enum MonitorListModel::MonitorRole;
    for (const int monitor : monitors) {
        const QModelIndex modelIndex = m_monitorListModel->index(monitor);
        m_monitorListModel->setData(modelIndex, "", (int)AppID);
        m_monitorListModel->setData(modelIndex, (int)ScreenPlayEnums::AppState::NotSet, (int)AppState);
        m_monitorListModel->setData(modelIndex, "", (int)PreviewImage);
        m_monitorListModel->setData(modelIndex, "", (int)PreviewWebP);
        m_monitorListModel->setData(modelIndex, "", (int)PreviewGIF);
        m_monitorListModel->setData(modelIndex, 0, (int)InstalledType);
    }
}

/*!
  \brief Parses one timeline wallpaper:

        "timelineWallpaper": [
            {
                "endTime": "08:32:00",
                "startTime": "00:00:00",
                "wallpaper": [
                    [...]
                ]
            },
*/
std::shared_ptr<WallpaperTimelineSection> ScreenPlayTimelineManager::findActiveWallpaperTimelineSection()
{
    for (auto& section : m_wallpaperTimelineSectionsList) {
        if (section->state == WallpaperTimelineSection::State::Active) {
            return section;
        }
    }
    return nullptr;
}

/*!
  \brief Returns the current active timline. There must always be an active timeline!
*/
std::shared_ptr<WallpaperTimelineSection>
ScreenPlayTimelineManager::findTimelineSectionForCurrentTime()
{
    const QTime currentTime = QTime::currentTime();
    for (const auto& section : m_wallpaperTimelineSectionsList) {
        if (section->containsTime(currentTime)) {
            return section;
        }
    }
    qCCritical(screenPlayTimelineManager) << "No active timeline";
    return nullptr;
}

std::shared_ptr<WallpaperTimelineSection> ScreenPlayTimelineManager::findTimelineSection(const int timelineIndex, const QString sectionIdentifier)
{
    for (const auto& section : m_wallpaperTimelineSectionsList) {
        if (section->identifier == sectionIdentifier && section->index == timelineIndex) {
            return section;
        }
    }
    qCCritical(screenPlayTimelineManager) << "No active timeline";
    return nullptr;
}

/*!
  \brief Loads a single timeline from the timelineWallpaper array.

        {
        "endTime": "07:10:19",
        "startTime": "02:34:12",
        "wallpaper": [
            {
                [...]
            }
        ]
    },
*/

QString ScreenPlayTimelineManager::timelineManagerErrorToString(TimelineManagerError error)
{
    switch (error) {
    case TimelineManagerError::None:
        return QObject::tr("No error");
    case TimelineManagerError::InvalidTimeFormat:
        return QObject::tr("Invalid time format in timeline configuration");
    case TimelineManagerError::TimelineSectionInitFailed:
        return QObject::tr("Failed to initialize timeline section");
    case TimelineManagerError::MissingRequiredFields:
        return QObject::tr("Missing required fields in timeline configuration");
    case TimelineManagerError::InvalidConfiguration:
        return QObject::tr("Invalid timeline configuration");
    }
    return QObject::tr("Unknown timeline error");
}

std::expected<bool, ScreenPlayTimelineManager::TimelineManagerError> ScreenPlayTimelineManager::addTimelineFromSettings(const QJsonObject& timelineObj)
{
    const QTime startTime = QTime::fromString(timelineObj.value("startTime").toString(), m_timelineTimeFormat);
    const QTime endTime = QTime::fromString(timelineObj.value("endTime").toString(), m_timelineTimeFormat);
    if (!startTime.isValid() || !endTime.isValid() || startTime >= endTime) {
        // Zero-length sections (start == end) are rejected the same as
        // negative-length — they cannot represent a real time window and
        // earlier bugs persisted them into profiles, snowballing into
        // multiple sections at the same timestamp on subsequent loads.
        qCCritical(screenPlayTimelineManager) << "Invalid time range, rejecting section:" << startTime.toString() << "->" << endTime.toString();
        return std::unexpected(TimelineManagerError::InvalidTimeFormat);
    }

    // If this is basic version and we already have a timeline, ignore additional ones
    if (m_globalVariables->isBasicVersion() && !m_wallpaperTimelineSectionsList.isEmpty()) {
        qCInfo(screenPlayTimelineManager) << "Basic version: Ignoring additional timeline sections";
        return true;
    }

    // For basic version, force timeline to span whole day.
    // Use separate mutable variables to avoid const_cast UB.
    QTime effectiveStartTime = startTime;
    QTime effectiveEndTime = endTime;
    if (m_globalVariables->isBasicVersion()) {
        const QTime defaultStartTime = QTime::fromString("00:00:00", m_timelineTimeFormat);
        const QTime defaultEndTime = QTime::fromString("23:59:59", m_timelineTimeFormat);
        if (startTime != defaultStartTime || endTime != defaultEndTime) {
            qCInfo(screenPlayTimelineManager) << "Basic version: Enforcing full day timeline span";
            effectiveStartTime = defaultStartTime;
            effectiveEndTime = defaultEndTime;
        }
    }

    auto newTimelineSection = std::make_shared<WallpaperTimelineSection>();
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::requestUpdateMonitorListModel, this, [this]() {
        updateMonitorListModelData(selectedTimelineIndex());
    });
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::requestSaveProfiles, this, &ScreenPlayTimelineManager::requestSaveProfiles);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::activeWallpaperCountChanged, this, &ScreenPlayTimelineManager::activeWallpaperCountChanged);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperRestartFailed, this, &ScreenPlayTimelineManager::handleWallpaperRestartFailed);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperAdded, this, &ScreenPlayTimelineManager::wallpaperAdded);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperRemoved, this, [this]() {
        emit notifyUiReloadTimelinePreviewImage();
    });

    newTimelineSection->startTime = effectiveStartTime;
    newTimelineSection->endTime = effectiveEndTime;
    newTimelineSection->settings = m_settings;
    newTimelineSection->globalVariables = m_globalVariables;
    newTimelineSection->relativePosition = m_util.calculateRelativePosition(effectiveEndTime);
    newTimelineSection->index = m_wallpaperTimelineSectionsList.length();
    newTimelineSection->identifier = m_util.generateRandomString(4);

    auto initResult = newTimelineSection->init(timelineObj.value("wallpaper").toArray());
    if (!initResult.has_value()) {
        qCWarning(screenPlayTimelineManager) << "Timeline section init failed:" << WallpaperTimelineSection::initErrorToString(initResult.error());
        return std::unexpected(TimelineManagerError::TimelineSectionInitFailed);
    }

    m_wallpaperTimelineSectionsList.append(newTimelineSection);
    emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());
    return true;
}

/*!
  \brief We always handle the endTimeString, because it is the handle for the
         timeline. The last, default, timeline does not have a handle.
*/
bool ScreenPlayTimelineManager::moveTimelineAt(const int index, const QString identifier, const float relativePosition, QString positionTimeString)
{
    Q_ASSERT(m_util.getTimeString(relativePosition) == positionTimeString);
    if (m_util.getTimeString(relativePosition) != positionTimeString) {
        qCDebug(screenPlayTimelineManager) << "Calculated time:" << m_util.getTimeString(relativePosition) << "Provided time:" << positionTimeString << relativePosition;
        qCCritical(screenPlayTimelineManager) << "Invalid time string";
        return false;
    }

    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    if (index < 0 || index >= m_wallpaperTimelineSectionsList.size()) {
        qCCritical(screenPlayTimelineManager) << "moveTimelineAt: invalid index" << index << "of" << m_wallpaperTimelineSectionsList.size();
        return false;
    }
    auto& wallpapterTimelineSection = m_wallpaperTimelineSectionsList.at(index);
    // QML and C++ agree on identifiers from creation/load on - a mismatch
    // means the UI index is stale (e.g. a concurrent remove reordered the
    // sections). Reject instead of moving the wrong section.
    if (wallpapterTimelineSection->identifier != identifier) {
        qCCritical(screenPlayTimelineManager) << "moveTimelineAt: identifier mismatch at index" << index
                                              << "have:" << wallpapterTimelineSection->identifier << "got:" << identifier;
        return false;
    }
    const QTime newPositionTime = QTime::fromString(positionTimeString, "hh:mm:ss");
    if (!newPositionTime.isValid()) {
        qCCritical(screenPlayTimelineManager) << "Unable to move with invalid time:" << positionTimeString;
        return false;
    }

    // Validate the minimum-section invariant against the *current* state
    // before mutating anything — otherwise a rejected drag would leave the
    // section's endTime updated but the next section's startTime stale.
    const auto timelineCount = m_wallpaperTimelineSectionsList.size();
    if (wallpapterTimelineSection->startTime.secsTo(newPositionTime) < minSectionSeconds) {
        qCWarning(screenPlayTimelineManager)
            << "Rejecting moveTimelineAt: moved section would be shorter than" << minSectionSeconds << "s";
        return false;
    }
    if (index + 1 < timelineCount) {
        const auto& next = m_wallpaperTimelineSectionsList.at(index + 1);
        if (newPositionTime.secsTo(next->endTime) < minSectionSeconds) {
            qCWarning(screenPlayTimelineManager)
                << "Rejecting moveTimelineAt: would collapse next section below" << minSectionSeconds << "s";
            return false;
        }
    }

    wallpapterTimelineSection->endTime = newPositionTime;
    wallpapterTimelineSection->relativePosition = relativePosition;

    // Only update the next timeline startTime
    // if we are not the last wallpaper, that always
    // must end at 24:00
    if (index + 1 < timelineCount) {
        auto& wallpapterTimelineSectionNext = m_wallpaperTimelineSectionsList.at(index + 1);
        wallpapterTimelineSectionNext->startTime = newPositionTime;
    }

    // printTimelines();
    emit requestSaveProfiles();
    return true;
}

/*!
    \brief  Checks if we need to display a different wallpaper at the current time. This function is
            only used to handle regular updates. We still have to manually update the timeline,
            when the user alters a timeline WallpaperData, for example by setting a new wallpaper.
            This happens in \sa setWallpaperAtMonitorTimelineIndex(). During this time, the update timer
            that calls this function will be paused.
*/
QCoro::Task<void> ScreenPlayTimelineManager::checkActiveWallpaperTimeline()
{
    // Verify timeline states
    int activeCount = 0;
    for (const auto& section : std::as_const(m_wallpaperTimelineSectionsList)) {
        if (section->state == WallpaperTimelineSection::State::Failed) {
            // Recover instead of deleting the user's section (the old
            // behavior) - drop whatever wallpapers are stuck in it and mark
            // it Inactive so it can be activated again on a later tick.
            qCWarning(screenPlayTimelineManager) << "Timeline" << section->identifier << "failed, recovering: clearing its wallpapers";
            for (const auto& wallpaper : section->wallpaperList) {
                // The cooperative close already failed for these - kill the
                // processes so clearing the list does not orphan them.
                wallpaper->terminate();
                clearMonitorModelEntries(wallpaper->monitors());
            }
            section->wallpaperList.clear();
            section->updateActiveWallpaperCounter();
            section->state = WallpaperTimelineSection::State::Inactive;
            co_return;
        }
        if (section->state == WallpaperTimelineSection::State::Active) {
            activeCount++;
        } else if (section->state != WallpaperTimelineSection::State::Inactive) {
            qCDebug(screenPlayTimelineManager) << "Timeline" << section->identifier << "in transition state:" << section->state;
            co_return;
        }
    }

    if (activeCount > 1) {
        qCCritical(screenPlayTimelineManager) << "Invalid timeline states - found" << activeCount << "active timelines, expected 1";
        printTimelines();
        co_return;
    }

    // Find current timelines
    std::shared_ptr<WallpaperTimelineSection> oldRunningTimeline = findActiveWallpaperTimelineSection();
    if (!oldRunningTimeline) {
        // Self-heal: after a failed startup or a recovered Failed section
        // there may be no Active section at all. Without this the check
        // would early-return forever and rotation would be dead until the
        // next app start.
        std::shared_ptr<WallpaperTimelineSection> currentTimeline = findTimelineSectionForCurrentTime();
        if (currentTimeline) {
            qCInfo(screenPlayTimelineManager) << "No active timeline - activating section for current time:" << currentTimeline->identifier;
            co_await activateTimeline(currentTimeline->index, currentTimeline->identifier);
            setActiveTimelineIndex(currentTimeline->index);
        } else {
            qCDebug(screenPlayTimelineManager) << "No timeline with state active found.";
            printTimelines();
        }
        co_return;
    }

    std::shared_ptr<WallpaperTimelineSection> newNotStartedTimeline = findTimelineSectionForCurrentTime();
    if (!newNotStartedTimeline) {
        qCCritical(screenPlayTimelineManager) << "No current timeline found. There must always be an active timeline.";
        co_return;
    }

    // Default state - timeline hasn't changed
    if (newNotStartedTimeline->index == oldRunningTimeline->index) {
        co_return;
    }

    // Collect all monitored indices
    std::set<int> affectedMonitors;

    // Add monitors from old timeline
    for (const auto& wallpaper : oldRunningTimeline->wallpaperList) {
        for (const auto& monitor : wallpaper->monitors()) {
            affectedMonitors.insert(monitor);
        }
    }

    // Add monitors from new timeline
    for (const auto& data : newNotStartedTimeline->wallpaperData()) {
        for (const auto& monitor : data.monitors()) {
            affectedMonitors.insert(monitor);
        }
    }

    // Set transition states
    oldRunningTimeline->state = WallpaperTimelineSection::State::Closing;
    newNotStartedTimeline->state = WallpaperTimelineSection::State::Starting;

    // Handle each monitor transition
    for (const int monitorIndex : affectedMonitors) {
        auto oldWallpaperOpt = oldRunningTimeline->screenPlayWallpaperByMonitorIndex(monitorIndex);
        auto newWallpaperDataOpt = newNotStartedTimeline->getWallpaperDataForMonitor(monitorIndex);

        // Case 1: No old wallpaper, but new wallpaper needed
        if (!oldWallpaperOpt.has_value() && newWallpaperDataOpt.has_value()) {
            const Result startSuccess = co_await startWallpaper(
                newNotStartedTimeline->index,
                newNotStartedTimeline->identifier,
                QVector<int> { monitorIndex });

            if (!startSuccess.success()) {
                // Drop only the broken wallpaper and keep transitioning.
                // Aborting here with a Failed state left the old section
                // stuck in Closing forever, freezing the whole rotation.
                qCCritical(screenPlayTimelineManager) << "Failed to start new wallpaper for monitor" << monitorIndex << "- dropping it";
                dropWallpaperFromSection(newNotStartedTimeline, monitorIndex, startSuccess.message());
            }
            continue;
        }

        // Case 2: Old wallpaper exists, but no new wallpaper needed
        if (oldWallpaperOpt.has_value() && !newWallpaperDataOpt.has_value()) {
            const Result stopSuccess = co_await stopWallpaper(
                oldRunningTimeline->index,
                oldRunningTimeline->identifier,
                QVector<int> { monitorIndex });

            if (!stopSuccess.success()) {
                qCCritical(screenPlayTimelineManager) << "Failed to stop old wallpaper for monitor" << monitorIndex;
                // Continue anyway to try handling other monitors
            }
            continue;
        }

        // Case 3: Both old and new wallpapers exist
        if (oldWallpaperOpt.has_value() && newWallpaperDataOpt.has_value()) {
            auto oldWallpaper = oldWallpaperOpt.value();
            auto newWallpaperData = newWallpaperDataOpt.value();

            if (m_util.isSameWallpaperRuntime(oldWallpaper->type(), newWallpaperData.type())) {
                // Can reuse runtime - do live replacement
                const auto oldRunningTimelineWallpaperDataBackup = oldRunningTimeline->getWallpaperDataForMonitor(monitorIndex);
                auto runningScreenPlayWallpaperOpt = oldRunningTimeline->takeScreenPlayWallpaperByMonitorIndex(QVector<int> { monitorIndex });

                if (!runningScreenPlayWallpaperOpt.has_value()) {
                    qCCritical(screenPlayTimelineManager) << "Failed to take existing wallpaper for monitor" << monitorIndex << "- skipping monitor";
                    continue;
                }

                auto runningScreenPlayWallpaper = runningScreenPlayWallpaperOpt.value();
                runningScreenPlayWallpaper->replaceLive(newWallpaperData);

                if (!newNotStartedTimeline->replaceScreenPlayWallpaperAtMonitorIndex(QVector<int> { monitorIndex }, runningScreenPlayWallpaper)) {
                    qCCritical(screenPlayTimelineManager) << "Failed to replace wallpaper for monitor" << monitorIndex << "- skipping monitor";
                    // The wallpaper was already taken from oldRunningTimeline. Return it there
                    // to prevent the process from running orphaned with no owning section.
                    oldRunningTimeline->replaceScreenPlayWallpaperAtMonitorIndex(QVector<int> { monitorIndex }, runningScreenPlayWallpaper);
                    continue;
                }

                // Restore the wallpaper in the old timeline
                if (oldRunningTimelineWallpaperDataBackup.has_value()) {
                    co_await setWallpaperAtMonitorTimelineIndex(
                        oldRunningTimelineWallpaperDataBackup.value(),
                        oldRunningTimeline->index,
                        oldRunningTimeline->identifier,
                        QVector<int> { monitorIndex });
                } else {
                    qCCritical(screenPlayTimelineManager) << "Failed to restore wallpaper backup for monitor" << monitorIndex;
                }
            } else {
                // Different runtime - must stop old and start new
                const Result removeSuccess = co_await stopWallpaper(
                    oldRunningTimeline->index,
                    oldRunningTimeline->identifier,
                    QVector<int> { monitorIndex });

                if (!removeSuccess.success()) {
                    // Old wallpaper still occupies the monitor - do not start
                    // a second one on top, but keep transitioning the rest.
                    qCCritical(screenPlayTimelineManager) << "Failed to remove old wallpaper for monitor" << monitorIndex << "- skipping monitor";
                    continue;
                }

                const Result startSuccess = co_await startWallpaper(
                    newNotStartedTimeline->index,
                    newNotStartedTimeline->identifier,
                    QVector<int> { monitorIndex });

                if (!startSuccess.success()) {
                    qCCritical(screenPlayTimelineManager) << "Failed to start new wallpaper for monitor" << monitorIndex << "- dropping it";
                    dropWallpaperFromSection(newNotStartedTimeline, monitorIndex, startSuccess.message());
                }
            }
        }
    }

    // Update final states
    oldRunningTimeline->state = WallpaperTimelineSection::State::Inactive;
    newNotStartedTimeline->state = WallpaperTimelineSection::State::Active;
    setActiveTimelineIndex(newNotStartedTimeline->index);

    emit notifyUiReloadTimelinePreviewImage();

    printTimelines();
}

std::optional<std::shared_ptr<WallpaperTimelineSection>> ScreenPlayTimelineManager::wallpaperSection(const int timelineIndex, const QString& sectionIdentifier)
{
    for (const auto& section : m_wallpaperTimelineSectionsList) {
        const bool indexMatches = section->index == timelineIndex;
        const bool sectionIdentifierMatches = section->identifier == sectionIdentifier;
        if (indexMatches && sectionIdentifierMatches) {
            return { section };
        }
    }
    qCCritical(screenPlayTimelineManager) << "No matching timeline for index:" << timelineIndex << "sectionIdentifier: " << sectionIdentifier;

    return std::nullopt;
}

std::optional<std::shared_ptr<ScreenPlayWallpaper>> ScreenPlayTimelineManager::screenPlayWallpaperAt(
    const int timelineIndex,
    const QString timelineIdentifier,
    const QVector<int> monitorIndex)
{
    using enum WallpaperTimelineSection::State;
    auto timelineSectionOpt = wallpaperSection(timelineIndex, timelineIdentifier);
    if (!timelineSectionOpt.has_value()) {
        return std::nullopt;
    }
    auto timelineSection = timelineSectionOpt.value();
    return timelineSection->screenPlayWallpaperByMonitorIndex(monitorIndex.first());
}

QCoro::Task<Result> ScreenPlayTimelineManager::startAllWallpaperAtTimelineIndex(const int timelineIndex)
{
    if (timelineIndex < 0 || timelineIndex >= m_wallpaperTimelineSectionsList.size())
        co_return Result { false, { }, QString("Invalid timeline index %1").arg(timelineIndex) };

    auto nextTimeline = m_wallpaperTimelineSectionsList.at(timelineIndex);
    auto result = co_await startSectionWallpapers(nextTimeline);
    co_return result;
}

/*!
  \brief Starts every wallpaper of \a timelineSection. A wallpaper that fails
         to start is dropped from the section instead of failing the whole
         section: marking the section Failed stranded the timeline state
         machine (a Closing predecessor was never resolved) and the old
         Failed-handling even deleted the entire user-configured section.
         The section always ends up Active so rotation keeps working.
*/
QCoro::Task<Result> ScreenPlayTimelineManager::startSectionWallpapers(std::shared_ptr<WallpaperTimelineSection> timelineSection)
{
    timelineSection->state = WallpaperTimelineSection::State::Starting;

    struct FailedWallpaper {
        QString appID;
        QString message;
        QVector<int> monitors;
    };
    std::vector<FailedWallpaper> failures;

    // Iterate over a copy: startWallpaper suspends, and the section's list
    // must not be mutated under the loop.
    const auto wallpapers = timelineSection->wallpaperList;
    for (const auto& wallpaper : wallpapers) {
        auto result = co_await startWallpaper(wallpaper);
        if (!result.success()) {
            const QString errorMessage = QString("Failed to start wallpaper: %1").arg(result.message());
            qCCritical(screenPlayTimelineManager) << errorMessage << wallpaper->absolutePath();
            // Kill a possibly half-started process (e.g. one that launched
            // but never connected within the timeout) before we drop our
            // bookkeeping for it.
            wallpaper->terminate();
            failures.push_back({ wallpaper->appID(), errorMessage, wallpaper->monitors() });
        }
    }

    for (const auto& failure : failures) {
        std::erase_if(timelineSection->wallpaperList, [&failure](const std::shared_ptr<ScreenPlayWallpaper>& wallpaper) {
            return wallpaper->appID() == failure.appID;
        });
        clearMonitorModelEntries(failure.monitors);
        emit wallpaperRestartFailed(failure.appID, failure.message);
    }
    if (!failures.empty()) {
        // Persist without the broken wallpaper so it does not come back on
        // the next start.
        emit requestSaveProfiles();
        timelineSection->updateActiveWallpaperCounter();
    }

    timelineSection->state = WallpaperTimelineSection::State::Active;
    co_return Result { true };
}

void ScreenPlayTimelineManager::validateTimelineSections() const
{
    if (m_wallpaperTimelineSectionsList.empty()) {
        return; // Nothing to validate if the list is empty
    }

    // Check if the first section starts at 00:00:00
    if (m_wallpaperTimelineSectionsList.front()->startTime != QTime(0, 0, 0)) {
        printTimelines();
        Q_ASSERT_X(false, "validateTimelineSections", "First timeline section must start at 00:00:00");
    }

    for (size_t i = 0; i < m_wallpaperTimelineSectionsList.size() - 1; ++i) {
        const auto& current = m_wallpaperTimelineSectionsList[i];
        const auto& next = m_wallpaperTimelineSectionsList[i + 1];

        // Check that start time is before end time for each section
        if (!(current->startTime < current->endTime)) {
            printTimelines();
            Q_ASSERT_X(false, "validateTimelineSections", "Start time must be before end time");
        }

        // Check that end time of current section matches start time of next section
        if (current->endTime != next->startTime) {
            printTimelines();
            Q_ASSERT_X(false, "validateTimelineSections", "End time of current section must match start time of next section");
        }

        // Check that indices are consecutive and match their position in the list
        if (current->index != static_cast<int>(i)) {
            printTimelines();
            Q_ASSERT_X(false, "validateTimelineSections", "Timeline section index must match its position in the list");
        }

        // Check that relative positions are in ascending order
        if (!(current->relativePosition < next->relativePosition)) {
            printTimelines();
            Q_ASSERT_X(false, "validateTimelineSections", "Relative positions must be in ascending order");
        }
    }

    // Check the last section
    const auto& last = m_wallpaperTimelineSectionsList.back();
    if (!(last->startTime < last->endTime)) {
        printTimelines();
        Q_ASSERT_X(false, "validateTimelineSections", "Start time must be before end time for the last section");
    }

    if (last->index != static_cast<int>(m_wallpaperTimelineSectionsList.size() - 1)) {
        printTimelines();
        Q_ASSERT_X(false, "validateTimelineSections", "Last timeline section index must match its position");
    }

    // Check that the last section ends at 23:59:59
    if (last->endTime != QTime(23, 59, 59)) {
        printTimelines();
        Q_ASSERT_X(false, "validateTimelineSections", "Last timeline section must end at 23:59:59");
    }
}

/*!
  \brief Makes the loaded sections cover the whole day from 00:00:00 to
         23:59:59 without gaps or overlaps.

  A section that fails to load leaves a gap, and nothing would be active
  while the clock is inside it. Each gap is closed by stretching the section
  before it; a gap at the start of the day by stretching the first section.
  Of several sections with the same start time only the first is kept.

  \return true if any section had to change.
*/
bool ScreenPlayTimelineManager::repairTimelineSections()
{
    if (m_wallpaperTimelineSectionsList.isEmpty()) {
        return false;
    }

    bool repaired = false;
    std::ranges::stable_sort(m_wallpaperTimelineSectionsList, { }, [](const auto& section) { return section->startTime; });

    const auto duplicates = std::ranges::unique(m_wallpaperTimelineSectionsList, { }, [](const auto& section) { return section->startTime; });
    if (!duplicates.empty()) {
        qCWarning(screenPlayTimelineManager) << "Dropping" << duplicates.size() << "timeline sections with a duplicate start time";
        m_wallpaperTimelineSectionsList.erase(duplicates.begin(), duplicates.end());
        emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());
        repaired = true;
    }

    const QTime dayStart(0, 0, 0);
    const QTime dayEnd(23, 59, 59);
    auto& first = m_wallpaperTimelineSectionsList.first();
    if (first->startTime != dayStart) {
        first->startTime = dayStart;
        repaired = true;
    }
    for (qsizetype i = 0; i + 1 < m_wallpaperTimelineSectionsList.size(); ++i) {
        auto& current = m_wallpaperTimelineSectionsList[i];
        const QTime nextStart = m_wallpaperTimelineSectionsList[i + 1]->startTime;
        if (current->endTime != nextStart) {
            current->endTime = nextStart;
            repaired = true;
        }
    }
    auto& last = m_wallpaperTimelineSectionsList.last();
    if (last->endTime != dayEnd) {
        last->endTime = dayEnd;
        repaired = true;
    }

    for (qsizetype i = 0; i < m_wallpaperTimelineSectionsList.size(); ++i) {
        auto& section = m_wallpaperTimelineSectionsList[i];
        section->index = i;
        section->relativePosition = m_util.calculateRelativePosition(section->endTime);
    }

    if (repaired) {
        qCWarning(screenPlayTimelineManager) << "Timeline did not cover the whole day, repaired it";
        printTimelines();
    }
    validateTimelineSections();
    return repaired;
}

void ScreenPlayTimelineManager::setSettings(const std::shared_ptr<Settings>& settings)
{
    m_settings = settings;
}

QCoro::Task<void> ScreenPlayTimelineManager::startup()
{
    // Start the rotation timer no matter what happens below. Returning early
    // without it left the whole timeline system dead for the session when a
    // single wallpaper failed to start at boot; checkActiveWallpaperTimeline
    // can recover from a failed or missing activation on a later tick.
    auto startTimer = qScopeGuard([this] { m_contentTimer.start(); });

    std::shared_ptr<WallpaperTimelineSection> currentTimeline = findTimelineSectionForCurrentTime();
    if (!currentTimeline) {
        qCCritical(screenPlayTimelineManager) << "No current timeline found. There must always be an active timeline.";
        co_return;
    }
    auto result = co_await activateTimeline(currentTimeline->index, currentTimeline->identifier);
    if (!result.success()) {
        qCCritical(screenPlayTimelineManager) << "Failed to activate timeline during startup:" << result.message();
        co_return;
    }
    printTimelines();
    setActiveTimelineIndex(currentTimeline->index);
}

void ScreenPlayTimelineManager::setMonitorListModel(const std::shared_ptr<MonitorListModel>& monitorListModel)
{
    m_monitorListModel = monitorListModel;
}

void ScreenPlayTimelineManager::updateMonitorListModelData(const int selectedTimelineIndex)
{
    if (m_wallpaperTimelineSectionsList.isEmpty()) {
        qCCritical(screenPlayTimelineManager) << "No m_wallpaperTimelineSectionsList is empty";
        return;
    }

    const auto& timeline = m_wallpaperTimelineSectionsList[selectedTimelineIndex];
    const auto monitors = MonitorListModel::getSystemMonitors();

    // Iterate through each monitor for wallpaper data in case the timeline is not
    // the active one
    for (const auto& monitor : monitors) {
        using enum MonitorListModel::MonitorRole;
        QModelIndex modelIndex = m_monitorListModel->index(monitor.m_monitorIndex);
        auto wallpaperDataOpt = timeline->getWallpaperDataForMonitor(monitor.m_monitorIndex);
        auto wallpaperOpt = timeline->screenPlayWallpaperByMonitorIndex(monitor.m_monitorIndex);
        if (wallpaperDataOpt.has_value()) {
            const WallpaperData wallpaperData = wallpaperDataOpt.value();
            const auto absolutePath = wallpaperData.absolutePath();
            const auto previewImg = absolutePath + "/" + wallpaperData.previewImage();
            const auto previewWebP = absolutePath + "/" + wallpaperData.previewWebP();
            const auto previewGIF = absolutePath + "/" + wallpaperData.previewGIF();
            m_monitorListModel->setData(modelIndex, previewImg, (int)PreviewImage);
            m_monitorListModel->setData(modelIndex, previewWebP, (int)PreviewWebP);
            m_monitorListModel->setData(modelIndex, previewGIF, (int)PreviewGIF);
            m_monitorListModel->setData(modelIndex, (int)wallpaperData.type(), (int)InstalledType);
            // wallpaperOpt is only populated when the timeline is active (process is running).
            // For inactive timelines we have config data but no running process.
            if (wallpaperOpt.has_value()) {
                auto activeWallpaper = wallpaperOpt.value();
                m_monitorListModel->setData(modelIndex, activeWallpaper->appID(), (int)AppID);
                m_monitorListModel->setData(modelIndex, (int)activeWallpaper->state(), (int)AppState);
            } else {
                m_monitorListModel->setData(modelIndex, "", (int)AppID);
                m_monitorListModel->setData(modelIndex, (int)ScreenPlayEnums::AppState::NotSet, (int)AppState);
            }
        } else {
            m_monitorListModel->setData(modelIndex, "", (int)PreviewImage);
            m_monitorListModel->setData(modelIndex, "", (int)PreviewWebP);
            m_monitorListModel->setData(modelIndex, "", (int)PreviewGIF);
            m_monitorListModel->setData(modelIndex, 0, (int)InstalledType);
            m_monitorListModel->setData(modelIndex, "", (int)AppID);
            m_monitorListModel->setData(modelIndex, (int)ScreenPlayEnums::AppState::NotSet, (int)AppState);
        }
    }

    // Emit signal to notify QML that the monitor data has been updated
    emit m_monitorListModel->monitorReloadCompleted();
}

void ScreenPlayTimelineManager::setGlobalVariables(const std::shared_ptr<GlobalVariables>& globalVariables)
{
    m_globalVariables = globalVariables;
}

const std::vector<WallpaperData> ScreenPlayTimelineManager::wallpaperData() const
{
    std::vector<WallpaperData> wallpaperDataFlatList;
    for (auto& timelineSection : m_wallpaperTimelineSectionsList) {
        for (auto& screenPlayWallpaper : timelineSection->wallpaperList) {
            wallpaperDataFlatList.push_back(screenPlayWallpaper->wallpaperData());
        }
    }

    return wallpaperDataFlatList;
}

/*!
  \brief Update m_wallpaperTimelineSectionsList index based on the startTime;
*/
void ScreenPlayTimelineManager::sortAndUpdateIndices()
{
    // Sort the vector based on startTime
    std::sort(m_wallpaperTimelineSectionsList.begin(), m_wallpaperTimelineSectionsList.end(),
        [](const auto& a, const auto& b) {
            return a->startTime < b->startTime;
        });

    // Update the indices based on new order
    for (int i = 0; i < m_wallpaperTimelineSectionsList.size(); ++i) {
        m_wallpaperTimelineSectionsList[i]->index = i;
    }
    validateTimelineSections();
}

/*!
  \brief Adds a new timeline at relative position. We always shrink the timeline at the input
         position and append the new one to the left. There must always (lightning) an active
         timeline section.

 */
bool ScreenPlayTimelineManager::addTimelineAt(const int index, const float relativeLinePosition, QString identifier)
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    // We always get the new endTime
    const QString newStopPosition = m_util.getTimeString(relativeLinePosition);
    QTime newStopPositionTime = QTime::fromString(newStopPosition, m_timelineTimeFormat);
    if (!newStopPositionTime.isValid()) {
        return false;
    }

    // IMPORTANT: The new element is always on the left. The first
    // handle always persists  because the
    // user can never delete it. It only gets "pushed" further
    // to the right, by increasing the size.

    //                         | Insert here
    //                         ˇ
    // |-----------------------------------------------|
    //                      0 ID: AAA
    //
    //
    // |-----------------------|-----------------------|
    //          0 ID: BBB             1 - ID: AAA
    // We directly get the new index of 0 in this example from qml

    auto newTimelineSection = std::make_shared<WallpaperTimelineSection>();
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::requestUpdateMonitorListModel, this, [this]() {
        updateMonitorListModelData(selectedTimelineIndex());
    });
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::requestSaveProfiles, this, &ScreenPlayTimelineManager::requestSaveProfiles);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::activeWallpaperCountChanged, this, &ScreenPlayTimelineManager::activeWallpaperCountChanged);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperRestartFailed, this, &ScreenPlayTimelineManager::handleWallpaperRestartFailed);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperAdded, this, &ScreenPlayTimelineManager::wallpaperAdded);
    QObject::connect(newTimelineSection.get(), &WallpaperTimelineSection::wallpaperRemoved, this, [this]() {
        emit notifyUiReloadTimelinePreviewImage();
    });
    newTimelineSection->settings = m_settings;
    newTimelineSection->globalVariables = m_globalVariables;
    newTimelineSection->index = index;
    newTimelineSection->relativePosition = relativeLinePosition;
    newTimelineSection->identifier = identifier;
    newTimelineSection->endTime = newStopPositionTime;

    if (m_wallpaperTimelineSectionsList.empty()) {
        newTimelineSection->startTime = QTime::fromString("00:00:00", m_timelineTimeFormat);
        // Default the state to active when we have no active, because there
        // must always be at least one active.
        newTimelineSection->state = WallpaperTimelineSection::State::Active;
        m_wallpaperTimelineSectionsList.push_back(newTimelineSection);
        emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());
    } else {
        // Find the correct position to insert the new section using C++23 ranges
        auto insertPosition = std::ranges::find_if(m_wallpaperTimelineSectionsList, [&](const auto& section) {
            return section->relativePosition > relativeLinePosition;
        });

        // Set the start time of the new section
        newTimelineSection->startTime = [&]() {
            if (insertPosition != m_wallpaperTimelineSectionsList.begin()) {
                return std::prev(insertPosition)->get()->endTime;
            }
            return QTime::fromString("00:00:00", m_timelineTimeFormat);
        }();

        // Enforce minSectionSeconds on both the new section and the
        // next section it would shrink. This subsumes the older zero-/
        // negative-length checks (a 0s section also fails the minimum)
        // and prevents the user from creating sub-second sections that
        // round-trip through the loader as start==end.
        if (newTimelineSection->startTime.secsTo(newTimelineSection->endTime) < minSectionSeconds) {
            qCWarning(screenPlayTimelineManager)
                << "Rejecting addTimelineAt: new section shorter than" << minSectionSeconds << "s at"
                << newTimelineSection->startTime.toString() << "->" << newTimelineSection->endTime.toString();
            return false;
        }
        if (insertPosition != m_wallpaperTimelineSectionsList.end()
            && newTimelineSection->endTime.secsTo((*insertPosition)->endTime) < minSectionSeconds) {
            qCWarning(screenPlayTimelineManager)
                << "Rejecting addTimelineAt: would collapse next section below" << minSectionSeconds << "s at"
                << newTimelineSection->endTime.toString();
            return false;
        }

        // Adjust the start time of the next section (if it exists)
        if (insertPosition != m_wallpaperTimelineSectionsList.end()) {
            (*insertPosition)->startTime = newTimelineSection->endTime;
        }

        // Insert the new section at the correct position
        m_wallpaperTimelineSectionsList.insert(insertPosition, newTimelineSection);
        emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());

        /* ASCII representation of the insertion process:
         *          * Case 1: Inserting at the beginning
         * Before:   |----A----|----B----|----C----|
         *           ^
         *        insertPosition
         *
         * After:    |--New--|----A----|----B----|----C----|
         *           ^       ^
         *           |       A.startTime = New.endTime
         *           New.startTime = 00:00:00
         *          * Case 2: Inserting in the middle
         * Before:   |----A----|----B----|----C----|
         *                     ^
         *                  insertPosition
         *
         * After:    |----A----|--New--|----B----|----C----|
         *                     ^       ^
         *                     |       B.startTime = New.endTime
         *                     New.startTime = A.endTime
         *          * Case 3: Inserting at the end
         * Before:   |----A----|----B----|----C----|
         *                                         ^
         *                                      insertPosition (end())
         *
         * After:    |----A----|----B----|----C----|--New--|
         *                                         ^
         *                                         New.startTime = C.endTime
         *          * Legend:
         * |     : Represents the start/end of a timeline section
         * ----  : Represents the duration of a timeline section
         * A,B,C : Existing timeline sections
         * New   : Newly inserted timeline section
         * ^     : Indicates the insertPosition
         * -->   : Indicates time adjustment
         */
    }

    sortAndUpdateIndices();
    // Inserting before the active section shifts its index by one.
    // m_activeTimelineIndex still points at the old slot, which now
    // belongs to a different section — re-read it from the section that
    // actually has State::Active so the QML rainbow stays put when the
    // UI next refreshes from the C++ index.
    if (auto activeSection = findActiveWallpaperTimelineSection()) {
        setActiveTimelineIndex(activeSection->index);
    }
    printTimelines();
    emit requestSaveProfiles();
    return true;
}

/*!
  \brief Qml function that removes all Timeline sections. Qml then creates
         a new default section.
*/
QCoro::Task<Result> ScreenPlayTimelineManager::removeAllTimlineSections()
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    // First check if there is any active wallpaper and disable it
    std::shared_ptr<WallpaperTimelineSection> activeTimelineSection = findActiveWallpaperTimelineSection();
    if (activeTimelineSection) {
        // First deactivate so the wallpaper has time to shutdown
        auto result = co_await stopTimelineAndClearWallpaperData(activeTimelineSection->index, activeTimelineSection->identifier, true);
        if (!result.success()) {
            co_return Result { false, { }, "Failed to stop and clear active timeline: " + result.message() };
        }
    }

    // After we have disconnected or timed out we remove the wallpaper
    m_wallpaperTimelineSectionsList.clear();
    emit timelineSectionCountChanged(0);

    // Do not call requestSaveProfiles, because qml will add
    // the default timeline after this function
    co_return Result { true };
}
/*!
  \brief Qml function that removes all wallpaper for the current Timeline section.
*/
QCoro::Task<Result> ScreenPlayTimelineManager::removeAllWallpaperFromActiveTimlineSections()
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    // First check if there is any active wallpaper and disable it
    std::shared_ptr<WallpaperTimelineSection> activeTimelineSection = findActiveWallpaperTimelineSection();
    if (activeTimelineSection) {
        // First deactivate so the wallpaper has time to shutdown
        auto result = co_await stopTimelineAndClearWallpaperData(activeTimelineSection->index, activeTimelineSection->identifier, false);
        if (!result.success()) {
            co_return Result { false, { }, "Failed to stop and clear wallpaper from active timeline: " + result.message() };
        }
    }
    co_return Result { true };
}

/*!
  \brief Qml function that removes a wallpaper from  a Timelinesection.
*/
QCoro::Task<Result> ScreenPlayTimelineManager::removeWallpaperAt(const int timelineIndex, const QString sectionIdentifier, const int monitorIndex)
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    QVector<int> monitorIndexList = { monitorIndex }; // TODO
    auto result = co_await removeWallpaper(timelineIndex, sectionIdentifier, monitorIndexList);
    co_return result;
}

/*!
  \brief Removes a timeline at a given index. Expands the timeline next to it
         to fill the space.
*/
QCoro::Task<Result> ScreenPlayTimelineManager::removeTimelineAt(const int index, const QString identifier)
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });
    printTimelines();

    const auto timelineCount = m_wallpaperTimelineSectionsList.size();
    if (timelineCount == 0) {
        co_return Result { false, { }, "Timeline is empty" };
    }
    if (timelineCount == 1) {
        co_return Result { false, { }, "Timeline must always have at least one element that spans across the whole timeline from 00:00:00 to 23:59:59" };
    }
    if (index < 0 || index >= timelineCount) {
        co_return Result { false, { }, QString("Invalid timeline index %1 (have %2 sections)").arg(index).arg(timelineCount) };
    }

    std::shared_ptr<WallpaperTimelineSection> wallpapterTimelineSection = m_wallpaperTimelineSectionsList.at(index);
    // Guard against stale UI indices: removals can suspend for seconds while
    // wallpapers shut down, during which another operation may have reordered
    // the sections. The identifier pins the request to the intended section.
    if (!identifier.isEmpty() && wallpapterTimelineSection->identifier != identifier) {
        co_return Result { false, { },
            QString("Timeline section at index %1 has identifier '%2', expected '%3' - the UI is out of sync, please retry")
                .arg(index)
                .arg(wallpapterTimelineSection->identifier, identifier) };
    }
    std::shared_ptr<WallpaperTimelineSection> activeTimelineSection = findTimelineSectionForCurrentTime();

    // ⚠️ Important: If we want to remove the currently active timeline
    // We must handle all transition in here and not in checkActiveWallpaperTimeline()!
    // This functions needs an active timeline to function and we remove it here.
    const bool removeActiveTimelineSection = wallpapterTimelineSection == activeTimelineSection;
    // Only sections that actually run need stopping. The current-time
    // section can legitimately be Inactive (before startup() ran, or in
    // unit tests) - stopTimelineAndClearWallpaperData would reject that.
    if (removeActiveTimelineSection && wallpapterTimelineSection->state == WallpaperTimelineSection::State::Active) {
        // First deactivate so the wallpaper has time to shutdown
        // TODO: Add transition if the next timeline to the right
        // has content
        auto result = co_await stopTimelineAndClearWallpaperData(activeTimelineSection->index, activeTimelineSection->identifier, true);
        if (!result.success()) {
            co_return Result { false, { }, "Failed to stop and clear active timeline: " + result.message() };
        }
    }

    // When we have two timelines, we know that only the first
    // timeline can be removed and the second one will then span
    // across the whole timeline
    //    remove     <- expand
    // |-----------|-----------|
    //       0          1
    if (timelineCount == 2) {
        if (index != 0) {
            co_return Result { false, { }, "Removing the last timeline is not allowed. This must always span the whole timeline" };
        }
        m_wallpaperTimelineSectionsList.removeAt(index);
        emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());
        auto nextTimeline = m_wallpaperTimelineSectionsList.first();
        nextTimeline->startTime = QTime::fromString("00:00:00", m_timelineTimeFormat);
        if (removeActiveTimelineSection) {
            auto result = co_await startAllWallpaperAtTimelineIndex(0);
            if (!result.success()) {
                co_return Result { false, { }, "Failed to start wallpapers in remaining timeline: " + result.message() };
            }
        }
        sortAndUpdateIndices();
        // The only surviving section is now at index 0 regardless of which
        // one was previously active — refresh active/selected so the UI's
        // rainbow indicator doesn't keep pointing at the removed slot.
        setActiveTimelineIndex(0);
        setSelectedTimelineIndex(0);
        printTimelines();
        co_return Result { true };
    }

    // Now handle all states where we have more than two timelines
    // There is no timeline before if we want to remove
    // the timeline at index 0. We do not need to make the same
    // check for the timelineAfter, because the last timeline
    // cannot be deleted
    QTime endTime;
    if (index == 0) {
        endTime = QTime::fromString("00:00:00", m_timelineTimeFormat);
    } else {
        endTime = m_wallpaperTimelineSectionsList.at(index - 1)->endTime;
    }

    // Check if there is a next timeline
    if (index + 1 >= timelineCount) {
        co_return Result { false, { }, "Cannot remove the last timeline section" };
    }

    std::shared_ptr<WallpaperTimelineSection> timelineAfter = m_wallpaperTimelineSectionsList.at(index + 1);
    //    before      remove     <- expand
    // |-----------|-----------|-----------|
    //       0          1           2
    // Now when removing timeline at index 1, the next (after)
    // wallpaper gets the remaining space
    timelineAfter->startTime = endTime;

    m_wallpaperTimelineSectionsList.removeAt(index);
    emit timelineSectionCountChanged(m_wallpaperTimelineSectionsList.size());
    sortAndUpdateIndices();

    int newTimelineIndex;
    if (removeActiveTimelineSection) {
        // The active section is gone. It is the *next* section that expands
        // backwards to cover the freed range (timelineAfter->startTime was
        // pulled back above), so that is the section covering the current
        // time now. sortAndUpdateIndices() already refreshed its index.
        newTimelineIndex = timelineAfter->index;
        auto result = co_await startAllWallpaperAtTimelineIndex(newTimelineIndex);
        if (!result.success()) {
            co_return Result { false, { }, "Failed to start wallpapers in remaining timeline: " + result.message() };
        }
    } else {
        // The active section survived. sortAndUpdateIndices() refreshed
        // its `index` to reflect the new ordering, so trust it instead
        // of computing a position relative to the removed slot — that
        // would land the active indicator on the wrong section whenever
        // a non-active section to the left of the active one is removed.
        newTimelineIndex = activeTimelineSection ? activeTimelineSection->index : 0;
    }

    printTimelines();
    setActiveTimelineIndex(newTimelineIndex);
    setSelectedTimelineIndex(newTimelineIndex);

    co_return Result { true };
}

QJsonArray ScreenPlayTimelineManager::timelineSections()
{
    QJsonArray sectionPositions;
    for (const std::shared_ptr<WallpaperTimelineSection>& timelineSection : m_wallpaperTimelineSectionsList) {
        sectionPositions.push_back(timelineSection->serialize());
    }
    return sectionPositions;
}

/*!
    \brief Snapshot of every live wallpaper process across all sections,
    including section and process state. Exposed via
    ScreenPlayManager::runningWallpapers so the UI and automated tests can
    verify which wallpaper actually runs after a timeline transition.
*/
QJsonArray ScreenPlayTimelineManager::runningWallpapers() const
{
    QJsonArray running;
    for (const std::shared_ptr<WallpaperTimelineSection>& section : m_wallpaperTimelineSectionsList) {
        for (const auto& wallpaper : section->wallpaperList) {
            QJsonArray monitors;
            for (const int monitor : wallpaper->monitors())
                monitors.append(monitor);
            running.append(QJsonObject {
                { "sectionIndex", section->index },
                { "sectionIdentifier", section->identifier },
                { "sectionState", QVariant::fromValue(section->state).toString() },
                { "appID", wallpaper->appID() },
                { "state", QVariant::fromValue(wallpaper->state()).toString() },
                { "absolutePath", wallpaper->wallpaperData().absolutePath() },
                { "previewImage", wallpaper->wallpaperData().previewImage() },
                { "title", wallpaper->wallpaperData().title() },
                { "monitors", monitors },
            });
        }
    }
    return running;
}

/*!
    \brief Toggles the frame pacing overlay in every connected wallpaper
    process (forwarded from the main window's Ctrl+Shift+F). Wallpapers that
    connect later start without the overlay - toggle again to include them.
*/
void ScreenPlayTimelineManager::setWallpaperFrameStats(const bool visible)
{
    QJsonObject msg;
    msg.insert("frameStatsOverlay", visible);
    for (const auto& section : std::as_const(m_wallpaperTimelineSectionsList)) {
        for (const auto& wallpaper : section->wallpaperList) {
            wallpaper->sendJsonMessage(msg);
        }
    }
}

/*!
    \brief Applies the global fps limit to every connected wallpaper that still
    inherits it (per-wallpaper fpsLimit == -1), capped by the fpsLimit in its
    project.json. Wallpapers with an explicit override keep their own value.
    Forwarded from the settings page.
*/
void ScreenPlayTimelineManager::setWallpaperFpsLimit(const int fps)
{
    Util util;
    for (const auto& section : std::as_const(m_wallpaperTimelineSectionsList)) {
        for (const auto& wallpaper : section->wallpaperList) {
            if (wallpaper->fpsLimit() >= 0)
                continue;
            QJsonObject msg;
            msg.insert("fpsLimit", util.effectiveFpsLimit(-1, fps, util.projectFpsLimit(wallpaper->wallpaperData().absolutePath())));
            wallpaper->sendJsonMessage(msg);
        }
    }
}

/*!
    \brief Logs the day as a bar with one cell per half hour, \c ▼ marking now,
    followed by every section and the wallpaper of each monitor. Called after
    most operations, so an unchanged timeline is not printed again.
*/
void ScreenPlayTimelineManager::printTimelines() const
{
    if (!screenPlayTimelineManager().isDebugEnabled())
        return;

    static constexpr int columns = 48;
    static constexpr int msecsPerColumn = 24 * 60 * 60 * 1000 / columns;
    const auto columnOf = [](const QTime& time) {
        return std::clamp(qRound(time.msecsSinceStartOfDay() / double(msecsPerColumn)), 0, columns);
    };
    const QTime currentTime = QTime::currentTime();

    QString hours;
    for (int hour = 0; hour <= 24; hour += 3)
        hours += QString::number(hour).rightJustified(2, '0').leftJustified(6);

    QString bar(columns, QChar(u'─'));
    QString labels(columns, ' ');
    QString details;
    for (const std::shared_ptr<WallpaperTimelineSection>& timeline : m_wallpaperTimelineSectionsList) {
        const int start = columnOf(timeline->startTime);
        const int labelWidth = qMax(0, columnOf(timeline->endTime) - start - 1);
        if (start > 0 && start < columns)
            bar[start] = QChar(u'┼');
        const QString name = "#" + QString::number(timeline->index) + " " + timeline->identifier;
        labels.replace(start + 1, labelWidth, name.left(labelWidth).leftJustified(labelWidth));

        details += QString(timeline->containsTime(currentTime) ? "▶ " : "  ") + name.leftJustified(8)
            + "  " + timeline->startTime.toString("HH:mm") + "-" + timeline->endTime.toString("HH:mm")
            + "  " + QVariant::fromValue(timeline->state).toString() + "\n";

        for (const auto& wallpaperData : timeline->wallpaperData()) {
            const auto running = std::ranges::find_if(timeline->wallpaperList, [&wallpaperData](const auto& wallpaper) {
                return wallpaper->monitors() == wallpaperData.monitors();
            });
            QStringList monitors;
            for (const int monitor : wallpaperData.monitors())
                monitors.append(QString::number(monitor));
            const QString state = running == timeline->wallpaperList.end()
                ? QString("not running")
                : QVariant::fromValue((*running)->state()).toString();
            details += "      M" + monitors.join(',') + "  "
                + QFileInfo(wallpaperData.absolutePath()).fileName().leftJustified(24) + "  " + state + "\n";
        }
    }
    bar[qMin(columnOf(currentTime), columns - 1)] = QChar(u'▼');
    while (labels.endsWith(' '))
        labels.chop(1);

    const QString body = "  " + hours.trimmed() + "\n  ├" + bar + "┤\n   " + labels + "\n" + details;
    if (body == m_lastPrintedTimelines)
        return;
    m_lastPrintedTimelines = body;
    qCDebug(screenPlayTimelineManager).noquote() << "Timeline at" << currentTime.toString("HH:mm") + "\n" + body.chopped(1);
}

/*!
 * \brief ScreenPlayTimelineManager::setValueAtMonitorTimelineIndex
 *        sets the given key, value at the selected wallpaper.
 *        Note:
 * \return
 */
QCoro::Task<Result> ScreenPlayTimelineManager::setValueAtMonitorTimelineIndex(
    const int monitorIndex,
    const int timelineIndex,
    const QString sectionIdentifier,
    const QString& key,
    const QVariant& value,
    const QString& category)
{
    auto wallpaperSectionOpt = wallpaperSection(timelineIndex, sectionIdentifier);
    if (!wallpaperSectionOpt.has_value())
        co_return Result { false, { }, QString("Unable to find timeline section for index %1 and identifier %2").arg(timelineIndex).arg(sectionIdentifier) };

    auto wallpaperSection = wallpaperSectionOpt.value();

    // Find the wallpaper for this monitor and update it directly
    for (auto& wallpaper : wallpaperSection->wallpaperList) {
        if (wallpaper->monitors().contains(monitorIndex)) {
            // Update the internal wallpaper data using fine-grained methods
            if (key == "volume") {
                wallpaper->updateVolume(value.toFloat());
            } else if (key == "fillmode") {
                auto fillMode = QVariantToEnum<Video::FillMode>(value, Video::FillMode::Cover);
                wallpaper->updateFillMode(fillMode);
            } else if (key == "fpsLimit") {
                wallpaper->updateFpsLimit(value.toInt());
            } else if (key == "godotFps") {
                auto godotFps = QVariantToEnum<Godot::Fps>(value, Godot::Fps::Fps60);
                wallpaper->updateGodotFps(godotFps);
            } else if (key == "godot3DScaleMode") {
                auto godot3DScaleMode = QVariantToEnum<Godot::ScaleMode3D>(value, Godot::ScaleMode3D::Bilinear);
                wallpaper->updateGodot3DScaleMode(godot3DScaleMode);
            } else if (key == "godot3DScale") {
                wallpaper->updateGodot3DScale(value.toFloat());
            } else if (!category.isEmpty()) {
                wallpaper->updateProperty(category, key, value);
            } else {
                co_return Result { false, { }, QString("Unknown key '%1' with empty category for wallpaper on monitor %2").arg(key).arg(monitorIndex) };
            }

            // If it's currently active, also send the update to the running process
            if (wallpaper->state() == ScreenPlayEnums::AppState::Active) {
                const auto success = wallpaper->setWallpaperValue(key, value, category);
                if (!success) {
                    qCWarning(screenPlayTimelineManager) << "Failed to send value to active wallpaper, but internal data was updated";
                }
            }
            co_return Result { true };
        }
    }

    co_return Result { false, { }, QString("No wallpaper found for monitor %1 in timeline section").arg(monitorIndex) };
}

QCoro::Task<Result> ScreenPlayTimelineManager::setWallpaperAtActiveMonitorTimelineIndex(
    WallpaperData wallpaperData,
    const int timelineIndex,
    const QString& sectionIdentifier,
    const QVector<int> monitorIndex)
{
    suspendContentTimer();
    auto updateTimer = qScopeGuard([this] { resumeContentTimer(); });

    auto wallpaperTimelineSectionOpt = wallpaperSection(timelineIndex, sectionIdentifier);
    if (!wallpaperTimelineSectionOpt.has_value()) {
        co_return Result { false, { }, "Unable to find timeline section for current time" };
    }
    auto wallpaperTimelineSection = wallpaperTimelineSectionOpt.value();
    auto runningWallpaperOpt = screenPlayWallpaperAt(timelineIndex, sectionIdentifier, wallpaperData.monitors());

    // When we have no wallpaper active, we can simply add and start
    if (!runningWallpaperOpt.has_value()) {
        wallpaperTimelineSection->addWallpaper(wallpaperData);
        const Result startWallpaperResult = co_await startWallpaper(
            timelineIndex,
            sectionIdentifier,
            monitorIndex);
        co_return startWallpaperResult;
    } else {
        auto runningWallpaper = runningWallpaperOpt.value();
        if (m_util.isSameWallpaperRuntime(wallpaperData.type(), runningWallpaper->type())) {
            auto runningScreenPlayWallpaperOpt = wallpaperTimelineSection->screenPlayWallpaperByMonitorIndex(runningWallpaper->monitors().first());
            if (!runningScreenPlayWallpaperOpt.has_value()) {
                qCCritical(screenPlayTimelineManager) << "No screenPlayWallpaperByMonitorIndex";
                co_return Result { false, { }, "Unable to screenPlayWallpaperByMonitorIndex" };
            }
            auto runningScreenPlayWallpaper = runningScreenPlayWallpaperOpt.value();
            const bool success = runningScreenPlayWallpaper->replaceLive(wallpaperData);
            if (!success)
                co_return Result { false, { }, "Unable to replaceLive" };

            if (!wallpaperTimelineSection->replaceScreenPlayWallpaperAtMonitorIndex(runningWallpaper->monitors(), runningScreenPlayWallpaper)) {
                qCCritical(screenPlayTimelineManager) << "No replaceScreenPlayWallpaperAtMonitorIndex";
                co_return Result { false, { }, "Unable to replaceScreenPlayWallpaperAtMonitorIndex" };
            }
            co_return Result { true };
        } else {
            auto runningWallpaper = runningWallpaperOpt.value();
            const Result removeWallpaperResult = co_await removeWallpaper(
                wallpaperTimelineSection->index,
                wallpaperTimelineSection->identifier,
                runningWallpaper->monitors());
            if (!removeWallpaperResult.success())
                co_return removeWallpaperResult;
            auto screenPlayWallpaper = wallpaperTimelineSection->addWallpaper(wallpaperData);
            const Result startWallpaperResult = co_await startWallpaper(screenPlayWallpaper);
            if (!startWallpaperResult.success())
                co_return startWallpaperResult;
            co_return Result { true };
        }
    }

    co_return Result { true };
}

QCoro::Task<Result> ScreenPlayTimelineManager::setWallpaperAtInactiveMonitorTimelineIndex(
    WallpaperData wallpaperData,
    const int timelineIndex,
    const QString& sectionIdentifier,
    const QVector<int> monitorIndex)
{
    auto screenPlayWallpaperOpt = screenPlayWallpaperAt(timelineIndex, sectionIdentifier, monitorIndex);
    const bool doesWallpaperAlreadyExistAtThisMonitor = screenPlayWallpaperOpt.has_value();
    if (doesWallpaperAlreadyExistAtThisMonitor) {
        screenPlayWallpaperOpt.value()->setWallpaperData(wallpaperData);
    } else {
        auto timelineSection = findTimelineSection(timelineIndex, sectionIdentifier);
        if (!timelineSection)
            co_return Result { false, { }, QString("Timeline section not found for index %1 and identifier %2").arg(timelineIndex).arg(sectionIdentifier) };
        timelineSection->addWallpaper(wallpaperData);
    }
    co_return Result { true };
}

QCoro::Task<Result> ScreenPlayTimelineManager::setWallpaperAtMonitorTimelineIndex(
    WallpaperData wallpaperData,
    const int timelineIndex,
    const QString& sectionIdentifier,
    const QVector<int> monitorIndex)
{
    auto currentTimeline = findTimelineSectionForCurrentTime();
    if (!currentTimeline) {
        co_return Result { false, { }, "Unable to find timeline section for current time" };
    }
    auto selectedTimelineOpt = findTimelineSection(timelineIndex, sectionIdentifier);
    if (!selectedTimelineOpt)
        co_return Result { false, { }, QString("Unable to find timeline section for given id: %1, %2").arg(QString::number(timelineIndex), sectionIdentifier) };

    if (currentTimeline == selectedTimelineOpt) {
        const auto success = co_await setWallpaperAtActiveMonitorTimelineIndex(wallpaperData, timelineIndex, sectionIdentifier, monitorIndex);
        co_return success;
    } else {
        const auto success = co_await setWallpaperAtInactiveMonitorTimelineIndex(wallpaperData, timelineIndex, sectionIdentifier, monitorIndex);
        co_return success;
    }
}

QJsonArray ScreenPlayTimelineManager::timelineWallpaperList()
{
    QJsonArray timelineWallpaperList { };
    for (const std::shared_ptr<WallpaperTimelineSection>& activeTimelineWallpaper : std::as_const(m_wallpaperTimelineSectionsList)) {
        QJsonObject timelineWallpaper;
        timelineWallpaper.insert("startTime", activeTimelineWallpaper->startTime.toString());
        timelineWallpaper.insert("endTime", activeTimelineWallpaper->endTime.toString());
        QJsonArray wallpaper;
        // Every timeline section can have multiple wallpaper
        for (const auto& wallpaperData : activeTimelineWallpaper->wallpaperData()) {
            wallpaper.append(wallpaperData.serialize());
        }
        timelineWallpaper.insert("wallpaper", wallpaper);

        timelineWallpaperList.append(timelineWallpaper);
    }
    return timelineWallpaperList;
}

int ScreenPlayTimelineManager::selectedTimelineIndex() const
{
    return m_selectedTimelineIndex;
}

int ScreenPlayTimelineManager::activeTimelineIndex() const
{
    return m_activeTimelineIndex;
}

void ScreenPlayTimelineManager::setSelectedTimelineIndex(int selectedTimelineIndex)
{
    if (m_selectedTimelineIndex == selectedTimelineIndex)
        return;
    m_selectedTimelineIndex = selectedTimelineIndex;
    emit selectedTimelineIndexChanged(m_selectedTimelineIndex);
}

void ScreenPlayTimelineManager::setActiveTimelineIndex(int activeTimelineIndex)
{
    if (m_activeTimelineIndex == activeTimelineIndex)
        return;
    m_activeTimelineIndex = activeTimelineIndex;
    emit activeTimelineIndexChanged(m_activeTimelineIndex);
}

void ScreenPlayTimelineManager::handleWallpaperRestartFailed(const QString& appID, const QString& message)
{
    // Update monitor list model
    if (m_monitorListModel) {
        auto timelineSection = findActiveWallpaperTimelineSection();
        if (!timelineSection) {
            qCCritical(screenPlayTimelineManager) << "No active timeline section found when handling wallpaper restart failed";
            return;
        }
        for (auto& activeWallpaper : timelineSection->wallpaperList) {
            if (activeWallpaper->appID() != appID)
                continue;
            for (const auto& monitor : activeWallpaper->monitors()) {
                // Use the new setMonitorData function to update multiple roles at once
                QHash<MonitorListModel::MonitorRole, QVariant> monitorData;
                monitorData[MonitorListModel::MonitorRole::AppState] = static_cast<int>(ScreenPlayEnums::AppState::NotSet);
                monitorData[MonitorListModel::MonitorRole::AppID] = "";
                monitorData[MonitorListModel::MonitorRole::InstalledType] = "";
                monitorData[MonitorListModel::MonitorRole::PreviewImage] = "";
                monitorData[MonitorListModel::MonitorRole::PreviewWebP] = "";
                monitorData[MonitorListModel::MonitorRole::PreviewGIF] = "";

                m_monitorListModel->setMonitorData(monitor, monitorData);
            }
        }
    }
    // Save so we do not start the broken wallpaper it next time
    emit requestSaveProfiles();
    // Note: notifyUiReloadTimelinePreviewImage is emitted via wallpaperRemoved signal
    // after the wallpaper is actually removed from wallpaperList
    emit wallpaperRestartFailed(appID, message);
}

// Start all ScreenPlayWallpaper processes of this current timeline

QCoro::Task<Result> ScreenPlayTimelineManager::activateTimeline(const int timelineIndex, const QString timelineIdentifier)
{
    using enum WallpaperTimelineSection::State;
    auto timelineSectionOpt = wallpaperSection(timelineIndex, timelineIdentifier);
    if (!timelineSectionOpt.has_value()) {
        co_return Result { false, { }, QString("Timeline section not found for index %1 and identifier %2").arg(timelineIndex).arg(timelineIdentifier) };
    }
    auto timelineSection = timelineSectionOpt.value();
    qCDebug(screenPlayTimelineManager) << "Attempting timeline activation:" << timelineIndex << timelineIdentifier << "current state:" << timelineSection->state;
    if (timelineSection->state == WallpaperTimelineSection::State::Closing) {
        qCDebug(screenPlayTimelineManager) << "Timeline already Closing:" << timelineIndex << timelineIdentifier;
        co_return Result { true, { }, "Timeline is already in closing state" };
    }
    // Allow activation if we're Inactive OR if we're already Starting
    if (timelineSection->state == Active) {
        qCDebug(screenPlayTimelineManager) << "Timeline already active:" << timelineIndex << timelineIdentifier;
        co_return Result { true, { }, "Timeline is already active" }; // Already active is a success case
    }

    if (timelineSection->state == Starting) {
        qCDebug(screenPlayTimelineManager) << "Timeline already starting:" << timelineIndex << timelineIdentifier;
        co_return Result { true, { }, "Timeline is already starting" }; // Already starting is a success case
    }

    if (timelineSection->state != Inactive && timelineSection->state != Failed) {
        qCCritical(screenPlayTimelineManager) << "Cannot activate timeline in state:" << timelineSection->state;
        co_return Result { false, { }, QString("Cannot activate timeline in state: %1").arg(QVariant::fromValue(timelineSection->state).toString()) };
    }

    qCDebug(screenPlayTimelineManager) << "Activate timeline:" << timelineIndex
                                       << timelineIdentifier
                                       << timelineSection->relativePosition
                                       << wallpaperData().size();

    // Broken wallpapers are dropped inside startSectionWallpapers; the
    // section always ends up Active so the rotation state machine never
    // strands on a Failed section.
    auto result = co_await startSectionWallpapers(timelineSection);
    qCDebug(screenPlayTimelineManager) << "Timeline activated:" << timelineIndex << timelineIdentifier;
    co_return result;
}

QCoro::Task<Result> ScreenPlayTimelineManager::stopTimelineAndClearWallpaperData(const int timelineIndex, const QString timelineIdentifier, const bool disableTimeline)
{
    using enum WallpaperTimelineSection::State;
    auto timelineSectionOpt = wallpaperSection(timelineIndex, timelineIdentifier);
    if (!timelineSectionOpt.has_value()) {
        co_return Result { false, { }, QString("Timeline section not found for index %1 and identifier %2").arg(timelineIndex).arg(timelineIdentifier) };
    }
    auto timelineSection = timelineSectionOpt.value();
    if (timelineSection->state != Active) {
        co_return Result { false, { }, QString("Timeline is not in active state: %1").arg(QVariant::fromValue(timelineSection->state).toString()) };
    }

    timelineSection->state = Closing;

    if (timelineSection->wallpaperList.empty()) {
        timelineSection->state = Inactive;
        co_return Result { true };
    }

    bool anyFailed = false;
    for (auto& activeWallpaper : timelineSection->wallpaperList) {
        auto result = co_await activeWallpaper->close();
        if (!result.success()) {
            anyFailed = true;
            // Mark as closing failed and update UI
            activeWallpaper->setState(ScreenPlayEnums::AppState::ClosingFailed);

            // Update monitor list model
            if (m_monitorListModel) {
                for (const auto& monitor : activeWallpaper->monitors()) {
                    QModelIndex modelIndex = m_monitorListModel->index(monitor);
                    m_monitorListModel->setData(modelIndex,
                        (int)ScreenPlayEnums::AppState::ClosingFailed,
                        (int)MonitorListModel::MonitorRole::AppState);
                }
            }
        }
    }

    if (anyFailed) {
        timelineSection->state = Failed; // Mark timeline as failed
        co_return Result { false, { }, QString("Unable to close one or more wallpapers") };
    }

    timelineSection->wallpaperList.clear();
    timelineSection->state = disableTimeline ? Inactive : Active;
    co_return Result { true };
}

QCoro::Task<Result> ScreenPlayTimelineManager::stopWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex)
{
    auto timelineSectionOpt = wallpaperSection(timelineIndex, timelineIdentifier);
    if (!timelineSectionOpt.has_value()) {
        co_return Result { false, { }, QString("Timeline section not found for index %1 and identifier %2").arg(timelineIndex).arg(timelineIdentifier) };
    }
    auto timelineSection = timelineSectionOpt.value();
    std::shared_ptr<ScreenPlayWallpaper> wallpaperToClose;
    auto wallpaperIt = std::find_if(timelineSection->wallpaperList.begin(), timelineSection->wallpaperList.end(),
        [monitorIndex](const auto& screenPlayWallpaper) {
            return screenPlayWallpaper && screenPlayWallpaper->monitors() == monitorIndex;
        });

    if (wallpaperIt != timelineSection->wallpaperList.end()) {
        wallpaperToClose = *wallpaperIt;
    }
    if (!wallpaperToClose)
        co_return Result { false, { }, QString("No wallpaper found for monitor index %1").arg(monitorIndex.first()) };

    auto result = co_await wallpaperToClose->close();
    if (!result.success()) {
        co_return Result { false, { }, QString("Failed to close wallpaper: %1").arg(result.message()) };
    }
    co_return Result { true };
}

QCoro::Task<Result> ScreenPlayTimelineManager::removeWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex)
{
    auto timelineSectionOpt = wallpaperSection(timelineIndex, timelineIdentifier);
    if (!timelineSectionOpt.has_value()) {
        co_return Result { false, { }, QString("Timeline section not found for index %1 and identifier %2").arg(timelineIndex).arg(timelineIdentifier) };
    }
    auto timelineSection = timelineSectionOpt.value();

    // IMPORTANT: First find and store the wallpaper we need to close
    std::shared_ptr<ScreenPlayWallpaper> wallpaperToClose;
    auto wallpaperIt = std::find_if(timelineSection->wallpaperList.begin(), timelineSection->wallpaperList.end(),
        [monitorIndex](const auto& screenPlayWallpaper) {
            return screenPlayWallpaper && screenPlayWallpaper->monitors() == monitorIndex;
        });

    if (wallpaperIt != timelineSection->wallpaperList.end()) {
        wallpaperToClose = *wallpaperIt;
    }

    if (!wallpaperToClose)
        co_return Result { false, { }, QString("No wallpaper found for monitor index %1").arg(monitorIndex.first()) };

    // First update state to Closing and reflect in monitor model
    wallpaperToClose->setState(ScreenPlayEnums::AppState::Closing);

    // Update monitor model to show Closing state
    if (m_monitorListModel) {
        for (const auto& monitor : monitorIndex) {
            QModelIndex modelIndex = m_monitorListModel->index(monitor);
            m_monitorListModel->setData(modelIndex,
                (int)ScreenPlayEnums::AppState::Closing,
                (int)MonitorListModel::MonitorRole::AppState);
        }
    }

    auto result = co_await wallpaperToClose->close();
    if (!result.success()) {
        // Update to ClosingFailed state
        wallpaperToClose->setState(ScreenPlayEnums::AppState::ClosingFailed);

        // Update monitor model with failed state
        if (m_monitorListModel) {
            for (const auto& monitor : monitorIndex) {
                QModelIndex modelIndex = m_monitorListModel->index(monitor);
                m_monitorListModel->setData(modelIndex,
                    (int)ScreenPlayEnums::AppState::ClosingFailed,
                    (int)MonitorListModel::MonitorRole::AppState);
            }
        }

        co_return Result { false, { }, QString("Failed to close wallpaper: %1").arg(result.message()) };
    }

    // Remove from list after close
    timelineSection->wallpaperList.erase(
        std::remove_if(timelineSection->wallpaperList.begin(), timelineSection->wallpaperList.end(),
            [&wallpaperToClose](const auto& wp) {
                return wp == wallpaperToClose;
            }),
        timelineSection->wallpaperList.end());

    // Update monitor model to show Inactive state
    if (m_monitorListModel) {
        for (const auto& monitor : monitorIndex) {
            QModelIndex modelIndex = m_monitorListModel->index(monitor);
            m_monitorListModel->setData(modelIndex,
                (int)ScreenPlayEnums::AppState::NotSet,
                (int)MonitorListModel::MonitorRole::AppState);
            m_monitorListModel->setData(modelIndex,
                "",
                (int)MonitorListModel::MonitorRole::PreviewImage);
            m_monitorListModel->setData(modelIndex,
                "",
                (int)MonitorListModel::MonitorRole::PreviewWebP);
            m_monitorListModel->setData(modelIndex,
                "",
                (int)MonitorListModel::MonitorRole::PreviewGIF);
        }
    }

    timelineSection->updateActiveWallpaperCounter();
    co_return Result { true };
}

QCoro::Task<Result> ScreenPlayTimelineManager::startWallpaper(const int timelineIndex, const QString timelineIdentifier, const QVector<int> monitorIndex)
{
    auto screenPlayWallpaperOpt = screenPlayWallpaperAt(timelineIndex, timelineIdentifier, monitorIndex);
    if (!screenPlayWallpaperOpt.has_value()) {
        co_return Result { false, { }, QString("No wallpaper found for timeline index %1, identifier %2, monitor index %3").arg(timelineIndex).arg(timelineIdentifier).arg(monitorIndex.first()) };
    }
    auto screenPlayWallpaper = screenPlayWallpaperOpt.value();
    auto result = co_await startWallpaper(screenPlayWallpaper);
    co_return result;
}

QCoro::Task<Result> ScreenPlayTimelineManager::startWallpaper(std::shared_ptr<ScreenPlayWallpaper> screenPlayWallpaper)
{
    screenPlayWallpaper->setState(ScreenPlayEnums::AppState::Starting);
    setMonitorModelAppState(screenPlayWallpaper->monitors(), ScreenPlayEnums::AppState::Starting);

    if (!screenPlayWallpaper->start()) {
        screenPlayWallpaper->setState(ScreenPlayEnums::AppState::StartingFailed);
        setMonitorModelAppState(screenPlayWallpaper->monitors(), ScreenPlayEnums::AppState::StartingFailed);
        co_return Result { false, { }, QString("Failed to start wallpaper: %1").arg(screenPlayWallpaper->absolutePath()) };
    }

    // Wait for the handshake without polling: the wallpaper reports Active
    // once its SDK connection is up, and the link's process watchdog reports
    // StartingFailed if it dies while loading. There is no fixed launch
    // budget - a slow Godot or HTML wallpaper may take as long as it likes
    // while its process is alive; the cap below only reaps a process that is
    // alive but never connects (hung).
    QElapsedTimer elapsed;
    elapsed.start();
    constexpr auto maxWait = std::chrono::milliseconds { 30 * 1000 };

    while (screenPlayWallpaper->state() == ScreenPlayEnums::AppState::Starting) {
        const auto remaining = maxWait - std::chrono::milliseconds { elapsed.elapsed() };
        if (remaining <= std::chrono::milliseconds::zero())
            break;

        // Ignores intermediate transitions and resumes on the next one.
        co_await qCoro(screenPlayWallpaper.get(), &ScreenPlayExternalProcess::stateChanged, remaining);
    }

    if (screenPlayWallpaper->isConnected()) {
        screenPlayWallpaper->setState(ScreenPlayEnums::AppState::Active);
        setMonitorModelAppState(screenPlayWallpaper->monitors(), ScreenPlayEnums::AppState::Active);
        qCInfo(screenPlayTimelineManager) << "Connected after" << elapsed.elapsed() << "ms";
        co_return Result { true };
    }

    if (screenPlayWallpaper->processState() != ProcessManager::ProcessState::Running) {
        screenPlayWallpaper->setState(ScreenPlayEnums::AppState::StartingFailed);
        setMonitorModelAppState(screenPlayWallpaper->monitors(), ScreenPlayEnums::AppState::StartingFailed);
        const QString reason = screenPlayWallpaper->exitReason();
        co_return Result { false, { },
            QString("Wallpaper process %1 exited after %2 ms before connecting: %3")
                    .arg(screenPlayWallpaper->processID())
                    .arg(elapsed.elapsed())
                    .arg(screenPlayWallpaper->absolutePath())
                + (reason.isEmpty() ? QString() : " " + reason) };
    }

    // The process is alive but never connected (hung)
    screenPlayWallpaper->setState(ScreenPlayEnums::AppState::Timeout);
    setMonitorModelAppState(screenPlayWallpaper->monitors(), ScreenPlayEnums::AppState::Timeout);

    co_return Result { false, { }, QString("Wallpaper process is still running but failed to connect within %1 ms: %2").arg(maxWait.count()).arg(screenPlayWallpaper->absolutePath()) };
}
}
