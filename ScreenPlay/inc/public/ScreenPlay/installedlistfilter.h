// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QSortFilterProxyModel>
#include <memory>

#include "ScreenPlay/installedlistmodel.h"

namespace ScreenPlay {

class InstalledListFilter : public QSortFilterProxyModel {
    Q_OBJECT
    QML_UNCREATABLE("")
    Q_PROPERTY(ScreenPlay::ContentTypes::SearchType searchType READ searchType NOTIFY sortChanged FINAL)

public:
    InstalledListFilter(const std::shared_ptr<InstalledListModel>& ilm);

    ScreenPlay::ContentTypes::SearchType searchType() const { return m_searchType; }

public slots:
    void sortBySearchType(const ScreenPlay::ContentTypes::SearchType searchType);
    void setSortOrder(const Qt::SortOrder sortOrder);
    void sortByName(const QString& name);
    void resetFilter();

signals:
    void sortChanged();

private:
    const std::shared_ptr<InstalledListModel> m_ilm;
    ScreenPlay::ContentTypes::SearchType m_searchType = ScreenPlay::ContentTypes::SearchType::All;
    Qt::SortOrder m_sortOrder = Qt::SortOrder::DescendingOrder;
};
}
