// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>

namespace ScreenPlay {

/*!
    \class ScreenPlay::TimeZones
    \brief IANA time zones for QML, which has no time zone support of its own.
*/
class TimeZones : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QStringList ids READ ids CONSTANT FINAL)

public:
    explicit TimeZones(QObject* parent = nullptr);

    QStringList ids() const;
    Q_INVOKABLE bool isValid(const QString& id) const;
    Q_INVOKABLE int offsetMinutes(const QString& id, const QDateTime& at) const;
    Q_INVOKABLE QString cityName(const QString& id) const;

private:
    mutable QStringList m_ids;
};

}
