// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlay/installedlistfilter.h"
#include "ScreenPlay/globalvariables.h"

namespace ScreenPlay {

/*!
    \class ScreenPlay::InstalledListFilter
    \inmodule ScreenPlay
    \brief  Proxy between Installed List Model and QML view to filter items.

    This class could be merged with the InstalledListModel in the future.
*/

/*!
  \brief Sets the default role type to "All" to display all available content. Needs a given
  \a ilm (InstalledListModel).
*/
InstalledListFilter::InstalledListFilter(const std::shared_ptr<InstalledListModel>& ilm)
    : QSortFilterProxyModel()
    , m_ilm(ilm)
{
    setSourceModel(m_ilm.get());
    setSortRole(static_cast<int>(InstalledListModel::ScreenPlayItem::LastModified));
    sort(0, m_sortOrder);
    emit sortChanged();
}

/*!
  rief Invoked when the user uses the quicksearch at the top right of the installed page.
  Filters by  name, which is matched against the project.json title.
*/
void InstalledListFilter::sortByName(const QString& name)
{
    beginFilterChange();
    m_name = name;
    endFilterChange(Direction::Rows);
    emit sortChanged();
}

/*!
    rief Sort by:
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
    if (m_searchType == searchType)
        return;
    // A reset instead of an incremental filter change: switching category
    // swaps most items, and the view then plays the same entrance animation as
    // when the page opens, instead of shrinking the old items while the new
    // ones fly in.
    beginResetModel();
    m_searchType = searchType;
    endResetModel();
    emit sortChanged();
}

/*!
    rief sets the sort order by date.
*/
void InstalledListFilter::setSortOrder(const Qt::SortOrder sortOrder)
{
    m_sortOrder = sortOrder;
    sort(0, m_sortOrder);
    emit sortChanged();
}

/*!
 rief Clears the name search.
*/
void InstalledListFilter::resetFilter()
{
    sortByName({ });
}

bool InstalledListFilter::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const
{
    const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
    if (m_searchType != ContentTypes::SearchType::All) {
        const auto searchType = index.data(static_cast<int>(InstalledListModel::ScreenPlayItem::SearchType)).value<ContentTypes::SearchType>();
        if (searchType != m_searchType)
            return false;
    }
    if (m_name.isEmpty())
        return true;
    return index.data(static_cast<int>(InstalledListModel::ScreenPlayItem::Title)).toString().contains(m_name, Qt::CaseInsensitive);
}

}

#include "moc_installedlistfilter.cpp"
