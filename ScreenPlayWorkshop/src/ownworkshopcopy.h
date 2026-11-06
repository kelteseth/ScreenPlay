// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>
#include <optional>

namespace ScreenPlayWorkshop {

/*!
    \class ScreenPlayWorkshop::OwnWorkshopCopy
    \inmodule ScreenPlayWorkshop
    \brief The author's editable copy of a published item, in their own content
           folder. Workshop updates are published from this copy, because Steam
           owns its download folder and replaces it on every update.
*/
class OwnWorkshopCopy {
public:
    struct Metadata {
        QString title;
        QString description;
        QStringList tags;
        QString previewPath;
    };

    static QString find(const QString& contentRoot, const QVariant& publishedFileID);
    static std::optional<Metadata> readMetadata(const QString& folder);
    static bool writeMetadata(const QString& folder, const QString& title, const QString& description, const QStringList& tags);
    static std::optional<QString> create(const QString& downloadFolder, const QString& contentRoot, const QVariant& publishedFileID,
        const QString& title, const QString& description, const QStringList& tags);
};

} // namespace ScreenPlayWorkshop
