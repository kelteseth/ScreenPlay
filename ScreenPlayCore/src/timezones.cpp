// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlayCore/timezones.h"

#include <QTimeZone>

namespace ScreenPlay {

TimeZones::TimeZones(QObject* parent)
    : QObject(parent)
{
}

/*!
    \brief The city time zones, like \c Europe/Oslo, sorted by name. Fixed
           offsets and legacy aliases such as \c US/Eastern are left out.
*/
QStringList TimeZones::ids() const
{
    if (!m_ids.isEmpty())
        return m_ids;
    static const QStringList regions { "Africa", "America", "Antarctica", "Asia", "Atlantic", "Australia", "Europe", "Indian", "Pacific" };
    const QList<QByteArray> available = QTimeZone::availableTimeZoneIds();
    for (const QByteArray& id : available) {
        const QString name = QString::fromLatin1(id);
        if (regions.contains(name.section('/', 0, 0)) && name.contains('/'))
            m_ids.append(name);
    }
    m_ids.sort();
    return m_ids;
}

bool TimeZones::isValid(const QString& id) const
{
    return QTimeZone::isTimeZoneIdAvailable(id.toLatin1());
}

/*!
    \brief Minutes the zone \a id is ahead of UTC at \a at, daylight saving
           time included. 0 for an unknown zone.
*/
int TimeZones::offsetMinutes(const QString& id, const QDateTime& at) const
{
    const QTimeZone zone(id.toLatin1());
    if (!zone.isValid())
        return 0;
    return zone.offsetFromUtc(at) / 60;
}

/*!
    \brief The last part of \a id, readable: \c America/New_York becomes
           "New York".
*/
QString TimeZones::cityName(const QString& id) const
{
    return id.section('/', -1).replace('_', ' ');
}

}

#include "moc_timezones.cpp"
