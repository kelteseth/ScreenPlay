// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/installedlistfilter.h"
#include "ScreenPlay/globalvariables.h"

#include <QSet>
#include <algorithm>
#include <utility>

namespace ScreenPlay {

namespace {
    constexpr int roleOf(const InstalledListModel::ScreenPlayItem item)
    {
        return static_cast<int>(item);
    }
}

/*!
    \class ScreenPlay::InstalledListFilter
    \inmodule ScreenPlay
    \brief Proxy between Installed List Model and QML view to filter and sort items.

    This is not a QSortFilterProxyModel because that one reports every new order
    as a layout change, which a GridView can only answer by rebuilding its items.
    Here a change is reported row by row, so items visibly move to their new place.
*/

/*!
  \brief Shows all content from \a sourceModel. The source must be a flat list
  that does not move its rows. \a settings keeps the sort options and can be null.
*/
InstalledListFilter::InstalledListFilter(const std::shared_ptr<QAbstractItemModel>& sourceModel, const std::shared_ptr<Settings>& settings)
    : QAbstractProxyModel()
    , m_sourceModel(sourceModel)
    , m_settings(settings)
{
    if (m_settings) {
        const int savedMode = m_settings->qSetting(QStringLiteral("InstalledSortMode"), std::to_underlying(SortMode::InstallDate)).toInt();
        if (savedMode == std::to_underlying(SortMode::LastUsed) || savedMode == std::to_underlying(SortMode::MostUsed))
            m_sortMode = static_cast<SortMode>(savedMode);
        m_favoritesOnTop = m_settings->qSetting(QStringLiteral("InstalledFavoritesOnTop"), true).toBool();
    }

    setSourceModel(m_sourceModel.get());
    m_rows = targetRows();

    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::modelAboutToBeReset, this, [this] { beginResetModel(); });
    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::modelReset, this, [this] {
        m_rows = targetRows();
        endResetModel();
    });
    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::dataChanged, this, &InstalledListFilter::onSourceDataChanged);
    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::rowsAboutToBeRemoved, this, [this](const QModelIndex&, const int first, const int last) {
        onSourceRowsAboutToBeRemoved(first, last);
    });
    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::rowsRemoved, this, [this](const QModelIndex&, const int first, const int last) {
        onSourceRowsRemoved(first, last);
    });
    QObject::connect(m_sourceModel.get(), &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex&, const int first, const int last) {
        onSourceRowsInserted(first, last);
    });
}

QModelIndex InstalledListFilter::index(const int row, const int column, const QModelIndex& parent) const
{
    return hasIndex(row, column, parent) ? createIndex(row, column) : QModelIndex();
}

QModelIndex InstalledListFilter::parent(const QModelIndex&) const
{
    return { };
}

int InstalledListFilter::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int InstalledListFilter::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : 1;
}

bool InstalledListFilter::hasChildren(const QModelIndex& parent) const
{
    return rowCount(parent) > 0;
}

QModelIndex InstalledListFilter::mapToSource(const QModelIndex& proxyIndex) const
{
    if (!proxyIndex.isValid() || proxyIndex.row() >= m_rows.size())
        return { };
    return m_sourceModel->index(m_rows.at(proxyIndex.row()), 0);
}

QModelIndex InstalledListFilter::mapFromSource(const QModelIndex& sourceIndex) const
{
    if (!sourceIndex.isValid())
        return { };
    const qsizetype row = m_rows.indexOf(sourceIndex.row());
    return row < 0 ? QModelIndex() : createIndex(static_cast<int>(row), 0);
}

/*!
  \brief Invoked when the user uses the quicksearch at the top right of the installed page.
  Filters by name, which is matched against the project.json title.
*/
void InstalledListFilter::sortByName(const QString& name)
{
    m_name = name;
    syncRows();
    emit sortChanged();
}

/*!
    \brief Sort by:
        All,
        Text,
        Wallpaper,
        Widget,
        Godot,
        QML,
        HTML,
*/
void InstalledListFilter::sortBySearchType(const ScreenPlay::ContentTypes::SearchType searchType)
{
    if (m_searchType == searchType && !m_favoritesOnly)
        return;
    // A reset instead of an incremental filter change: switching category
    // swaps most items, and the view then plays the same entrance animation as
    // when the page opens, instead of shrinking the old items while the new
    // ones fly in.
    beginResetModel();
    m_searchType = searchType;
    m_favoritesOnly = false;
    m_rows = targetRows();
    endResetModel();
    emit sortChanged();
}

/*!
    \brief Shows only the favorites, of any content type.
*/
void InstalledListFilter::showFavorites()
{
    if (m_favoritesOnly)
        return;
    beginResetModel();
    m_searchType = ContentTypes::SearchType::All;
    m_favoritesOnly = true;
    m_rows = targetRows();
    endResetModel();
    emit sortChanged();
}

/*!
    \brief Keeps the favorites above everything else, in both sort directions.
*/
void InstalledListFilter::setFavoritesOnTop(const bool favoritesOnTop)
{
    if (m_favoritesOnTop == favoritesOnTop)
        return;
    m_favoritesOnTop = favoritesOnTop;
    if (m_settings)
        m_settings->setqSetting(QStringLiteral("InstalledFavoritesOnTop"), m_favoritesOnTop);
    syncRows();
    emit sortChanged();
}

void InstalledListFilter::setSortMode(const SortMode sortMode)
{
    if (m_sortMode == sortMode)
        return;
    m_sortMode = sortMode;
    if (m_settings)
        m_settings->setqSetting(QStringLiteral("InstalledSortMode"), std::to_underlying(m_sortMode));
    syncRows();
    emit sortChanged();
}

int InstalledListFilter::sortRole() const
{
    switch (m_sortMode) {
    case SortMode::LastUsed:
        return roleOf(InstalledListModel::ScreenPlayItem::LastUsed);
    case SortMode::MostUsed:
        return roleOf(InstalledListModel::ScreenPlayItem::RecentUsageSeconds);
    case SortMode::InstallDate:
        break;
    }
    return roleOf(InstalledListModel::ScreenPlayItem::LastModified);
}

/*!
    \brief sets the sort order by date.
*/
void InstalledListFilter::setSortOrder(const Qt::SortOrder sortOrder)
{
    m_sortOrder = sortOrder;
    syncRows();
    emit sortChanged();
}

/*!
 \brief Clears the name search.
*/
void InstalledListFilter::resetFilter()
{
    sortByName({ });
}

bool InstalledListFilter::acceptsSourceRow(const int sourceRow) const
{
    const QModelIndex index = m_sourceModel->index(sourceRow, 0);
    if (m_favoritesOnly && !index.data(roleOf(InstalledListModel::ScreenPlayItem::IsFavorite)).toBool())
        return false;
    if (m_searchType != ContentTypes::SearchType::All) {
        const auto searchType = index.data(roleOf(InstalledListModel::ScreenPlayItem::SearchType)).value<ContentTypes::SearchType>();
        if (searchType != m_searchType)
            return false;
    }
    if (m_name.isEmpty())
        return true;
    return index.data(roleOf(InstalledListModel::ScreenPlayItem::Title)).toString().contains(m_name, Qt::CaseInsensitive);
}

/*!
    \brief Items with the same value, such as everything that was never used,
    keep the install date order.
*/
bool InstalledListFilter::sortsBefore(const int leftSourceRow, const int rightSourceRow) const
{
    const QModelIndex left = m_sourceModel->index(leftSourceRow, 0);
    const QModelIndex right = m_sourceModel->index(rightSourceRow, 0);

    if (m_favoritesOnTop) {
        const int favoriteRole = roleOf(InstalledListModel::ScreenPlayItem::IsFavorite);
        const bool leftFavorite = left.data(favoriteRole).toBool();
        const bool rightFavorite = right.data(favoriteRole).toBool();
        if (leftFavorite != rightFavorite)
            return leftFavorite;
    }

    QPartialOrdering order = QVariant::compare(left.data(sortRole()), right.data(sortRole()));
    if (order == QPartialOrdering::Equivalent) {
        const int installDateRole = roleOf(InstalledListModel::ScreenPlayItem::LastModified);
        order = QVariant::compare(left.data(installDateRole), right.data(installDateRole));
    }
    return order == (m_sortOrder == Qt::AscendingOrder ? QPartialOrdering::Less : QPartialOrdering::Greater);
}

QList<int> InstalledListFilter::targetRows() const
{
    QList<int> rows;
    const int sourceRowCount = m_sourceModel->rowCount();
    for (int sourceRow = 0; sourceRow < sourceRowCount; ++sourceRow) {
        if (acceptsSourceRow(sourceRow))
            rows.append(sourceRow);
    }
    std::ranges::stable_sort(rows, [this](const int left, const int right) { return sortsBefore(left, right); });
    return rows;
}

/*!
    \brief Brings the visible rows to the current filter and order with single
    remove, move and insert steps. The GridView collects the steps of one change
    and animates them together.
*/
void InstalledListFilter::syncRows()
{
    const QList<int> target = targetRows();

    const QSet<int> targetSet(target.cbegin(), target.cend());
    for (qsizetype row = m_rows.size() - 1; row >= 0; --row) {
        if (targetSet.contains(m_rows.at(row)))
            continue;
        beginRemoveRows({ }, static_cast<int>(row), static_cast<int>(row));
        m_rows.removeAt(row);
        endRemoveRows();
    }

    const QSet<int> kept(m_rows.cbegin(), m_rows.cend());
    qsizetype keptRow = 0;
    for (const int sourceRow : target) {
        if (!kept.contains(sourceRow))
            continue;
        if (m_rows.at(keptRow) != sourceRow) {
            const qsizetype from = m_rows.indexOf(sourceRow, keptRow + 1);
            beginMoveRows({ }, static_cast<int>(from), static_cast<int>(from), { }, static_cast<int>(keptRow));
            m_rows.move(from, keptRow);
            endMoveRows();
        }
        ++keptRow;
    }

    for (qsizetype first = 0; first < target.size(); ++first) {
        if (kept.contains(target.at(first)))
            continue;
        qsizetype last = first;
        while (last + 1 < target.size() && !kept.contains(target.at(last + 1)))
            ++last;
        beginInsertRows({ }, static_cast<int>(first), static_cast<int>(last));
        for (qsizetype row = first; row <= last; ++row)
            m_rows.insert(row, target.at(row));
        endInsertRows();
        first = last;
    }
}

void InstalledListFilter::onSourceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles)
{
    for (int sourceRow = topLeft.row(); sourceRow <= bottomRight.row(); ++sourceRow) {
        const QModelIndex changed = mapFromSource(m_sourceModel->index(sourceRow, 0));
        if (changed.isValid())
            emit dataChanged(changed, changed, roles);
    }

    const QList<int> rolesThatPlaceAnItem {
        roleOf(InstalledListModel::ScreenPlayItem::IsFavorite),
        roleOf(InstalledListModel::ScreenPlayItem::SearchType),
        roleOf(InstalledListModel::ScreenPlayItem::Title),
        roleOf(InstalledListModel::ScreenPlayItem::LastModified),
        roleOf(InstalledListModel::ScreenPlayItem::LastUsed),
        roleOf(InstalledListModel::ScreenPlayItem::RecentUsageSeconds),
    };
    const bool placementChanged = roles.isEmpty() || std::ranges::any_of(rolesThatPlaceAnItem, [&](const int role) { return roles.contains(role); });
    if (placementChanged)
        syncRows();
}

void InstalledListFilter::onSourceRowsAboutToBeRemoved(const int first, const int last)
{
    for (qsizetype row = m_rows.size() - 1; row >= 0; --row) {
        if (m_rows.at(row) < first || m_rows.at(row) > last)
            continue;
        beginRemoveRows({ }, static_cast<int>(row), static_cast<int>(row));
        m_rows.removeAt(row);
        endRemoveRows();
    }
}

void InstalledListFilter::onSourceRowsRemoved(const int first, const int last)
{
    const int count = last - first + 1;
    for (int& sourceRow : m_rows) {
        if (sourceRow > last)
            sourceRow -= count;
    }
}

void InstalledListFilter::onSourceRowsInserted(const int first, const int last)
{
    const int count = last - first + 1;
    for (int& sourceRow : m_rows) {
        if (sourceRow >= first)
            sourceRow += count;
    }
    syncRows();
}

}

#include "moc_installedlistfilter.cpp"
