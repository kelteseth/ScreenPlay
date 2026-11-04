// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QAbstractProxyModel>
#include <QList>
#include <memory>

#include "ScreenPlay/installedlistmodel.h"

namespace ScreenPlay {

class InstalledListFilter : public QAbstractProxyModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(ScreenPlay::ContentTypes::SearchType searchType READ searchType NOTIFY sortChanged FINAL)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly NOTIFY sortChanged FINAL)
    Q_PROPERTY(QString searchText READ searchText NOTIFY sortChanged FINAL)
    Q_PROPERTY(bool favoritesOnTop READ favoritesOnTop WRITE setFavoritesOnTop NOTIFY sortChanged FINAL)
    Q_PROPERTY(SortMode sortMode READ sortMode WRITE setSortMode NOTIFY sortChanged FINAL)

public:
    enum class SortMode {
        InstallDate,
        LastUsed,
        MostUsed,
    };
    Q_ENUM(SortMode)

    InstalledListFilter(const std::shared_ptr<QAbstractItemModel>& sourceModel, const std::shared_ptr<Settings>& settings);

    ScreenPlay::ContentTypes::SearchType searchType() const { return m_searchType; }
    bool favoritesOnly() const { return m_favoritesOnly; }
    QString searchText() const { return m_name; }
    bool favoritesOnTop() const { return m_favoritesOnTop; }
    SortMode sortMode() const { return m_sortMode; }

    QModelIndex index(int row, int column, const QModelIndex& parent = { }) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    int rowCount(const QModelIndex& parent = { }) const override;
    int columnCount(const QModelIndex& parent = { }) const override;
    bool hasChildren(const QModelIndex& parent = { }) const override;
    QModelIndex mapToSource(const QModelIndex& proxyIndex) const override;
    QModelIndex mapFromSource(const QModelIndex& sourceIndex) const override;

public slots:
    void sortBySearchType(const ScreenPlay::ContentTypes::SearchType searchType);
    void showFavorites();
    void setFavoritesOnTop(const bool favoritesOnTop);
    void setSortMode(const SortMode sortMode);
    void setSortOrder(const Qt::SortOrder sortOrder);
    void sortByName(const QString& name);
    void resetFilter();

signals:
    void sortChanged();

private:
    bool acceptsSourceRow(int sourceRow) const;
    bool sortsBefore(int leftSourceRow, int rightSourceRow) const;
    int sortRole() const;
    QList<int> targetRows() const;
    void syncRows();
    void onSourceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles);
    void onSourceRowsAboutToBeRemoved(int first, int last);
    void onSourceRowsRemoved(int first, int last);
    void onSourceRowsInserted(int first, int last);

private:
    const std::shared_ptr<QAbstractItemModel> m_sourceModel;
    const std::shared_ptr<Settings> m_settings;
    // Source row of every visible item, in display order.
    QList<int> m_rows;
    bool m_favoritesOnly { false };
    bool m_favoritesOnTop { true };
    SortMode m_sortMode { SortMode::InstallDate };
    ScreenPlay::ContentTypes::SearchType m_searchType = ScreenPlay::ContentTypes::SearchType::All;
    QString m_name;
    Qt::SortOrder m_sortOrder = Qt::SortOrder::DescendingOrder;
};
}
