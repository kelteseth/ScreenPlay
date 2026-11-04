// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include <QAbstractItemModelTester>
#include <QDateTime>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTest>
#include <memory>

#include "ScreenPlay/installedlistfilter.h"

using ScreenPlay::InstalledListFilter;
using Role = ScreenPlay::InstalledListModel::ScreenPlayItem;

namespace {
int roleOf(const Role role)
{
    return static_cast<int>(role);
}
}

class tst_InstalledListFilter : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void defaultOrder_isNewestInstallFirst();
    void sortMode_movesRowsWithoutRebuildingTheList();
    void sortOrder_movesRowsWithoutRebuildingTheList();
    void favorite_movesOnlyThatItemToTheTop();
    void favoritesOnTop_canBeTurnedOff();
    void lastUsed_changeMovesTheItem();
    void search_removesAndInsertsRows();
    void favoritesTab_removesAnUnfavoritedItem();
    void sourceRows_insertAndRemoveKeepTheMapping();
    void sourceReset_rebuildsTheList();

private:
    void addItem(const QString& title, int installDay, qint64 recentSeconds = 0);
    int sourceRowOf(const QString& title) const;
    void setFavorite(const QString& title, bool favorite);
    QStringList titles() const;

    std::shared_ptr<QStandardItemModel> m_source;
    std::unique_ptr<InstalledListFilter> m_filter;
    std::unique_ptr<QAbstractItemModelTester> m_tester;
};

void tst_InstalledListFilter::init()
{
    m_source = std::make_shared<QStandardItemModel>();
    addItem("old", 1, 10);
    addItem("middle", 2, 30);
    addItem("new", 3, 20);
    m_filter = std::make_unique<InstalledListFilter>(m_source, nullptr);
    m_tester = std::make_unique<QAbstractItemModelTester>(m_filter.get(), QAbstractItemModelTester::FailureReportingMode::QtTest);
}

void tst_InstalledListFilter::cleanup()
{
    m_tester.reset();
    m_filter.reset();
    m_source.reset();
}

void tst_InstalledListFilter::addItem(const QString& title, const int installDay, const qint64 recentSeconds)
{
    auto* item = new QStandardItem();
    item->setData(title, roleOf(Role::Title));
    item->setData(QDate(2026, 1, installDay).startOfDay(), roleOf(Role::LastModified));
    item->setData(recentSeconds, roleOf(Role::RecentUsageSeconds));
    item->setData(QDateTime(), roleOf(Role::LastUsed));
    item->setData(false, roleOf(Role::IsFavorite));
    m_source->appendRow(item);
}

int tst_InstalledListFilter::sourceRowOf(const QString& title) const
{
    return m_source->match(m_source->index(0, 0), roleOf(Role::Title), title, 1, Qt::MatchExactly).constFirst().row();
}

void tst_InstalledListFilter::setFavorite(const QString& title, const bool favorite)
{
    m_source->item(sourceRowOf(title))->setData(favorite, roleOf(Role::IsFavorite));
}

QStringList tst_InstalledListFilter::titles() const
{
    QStringList result;
    for (int row = 0; row < m_filter->rowCount(); ++row)
        result.append(m_filter->index(row, 0).data(roleOf(Role::Title)).toString());
    return result;
}

void tst_InstalledListFilter::defaultOrder_isNewestInstallFirst()
{
    QCOMPARE(titles(), QStringList({ "new", "middle", "old" }));
}

void tst_InstalledListFilter::sortMode_movesRowsWithoutRebuildingTheList()
{
    QSignalSpy resets(m_filter.get(), &QAbstractItemModel::modelReset);
    QSignalSpy layouts(m_filter.get(), &QAbstractItemModel::layoutChanged);
    QSignalSpy moves(m_filter.get(), &QAbstractItemModel::rowsMoved);

    m_filter->setSortMode(InstalledListFilter::SortMode::MostUsed);

    QCOMPARE(titles(), QStringList({ "middle", "new", "old" }));
    QCOMPARE(resets.count(), 0);
    QCOMPARE(layouts.count(), 0);
    QVERIFY(moves.count() > 0);
}

void tst_InstalledListFilter::sortOrder_movesRowsWithoutRebuildingTheList()
{
    QSignalSpy resets(m_filter.get(), &QAbstractItemModel::modelReset);
    QSignalSpy layouts(m_filter.get(), &QAbstractItemModel::layoutChanged);

    m_filter->setSortOrder(Qt::AscendingOrder);

    QCOMPARE(titles(), QStringList({ "old", "middle", "new" }));
    QCOMPARE(resets.count(), 0);
    QCOMPARE(layouts.count(), 0);
}

void tst_InstalledListFilter::favorite_movesOnlyThatItemToTheTop()
{
    QSignalSpy resets(m_filter.get(), &QAbstractItemModel::modelReset);
    QSignalSpy moves(m_filter.get(), &QAbstractItemModel::rowsMoved);

    setFavorite("old", true);

    QCOMPARE(titles(), QStringList({ "old", "new", "middle" }));
    QCOMPARE(resets.count(), 0);
    QCOMPARE(moves.count(), 1);

    m_filter->setSortOrder(Qt::AscendingOrder);
    QCOMPARE(titles(), QStringList({ "old", "middle", "new" }));
}

void tst_InstalledListFilter::favoritesOnTop_canBeTurnedOff()
{
    setFavorite("old", true);
    QVERIFY(m_filter->favoritesOnTop());

    m_filter->setFavoritesOnTop(false);
    QCOMPARE(titles(), QStringList({ "new", "middle", "old" }));

    setFavorite("middle", true);
    QCOMPARE(titles(), QStringList({ "new", "middle", "old" }));

    m_filter->setFavoritesOnTop(true);
    QCOMPARE(titles(), QStringList({ "middle", "old", "new" }));
}

void tst_InstalledListFilter::lastUsed_changeMovesTheItem()
{
    m_filter->setSortMode(InstalledListFilter::SortMode::LastUsed);
    QCOMPARE(titles(), QStringList({ "new", "middle", "old" }));

    m_source->item(sourceRowOf("old"))->setData(QDate(2026, 2, 1).startOfDay(), roleOf(Role::LastUsed));
    QCOMPARE(titles(), QStringList({ "old", "new", "middle" }));
}

void tst_InstalledListFilter::search_removesAndInsertsRows()
{
    QSignalSpy resets(m_filter.get(), &QAbstractItemModel::modelReset);
    QSignalSpy removes(m_filter.get(), &QAbstractItemModel::rowsRemoved);
    QSignalSpy inserts(m_filter.get(), &QAbstractItemModel::rowsInserted);

    m_filter->sortByName("OLD");
    QCOMPARE(titles(), QStringList({ "old" }));
    QCOMPARE(removes.count(), 2);

    m_filter->resetFilter();
    QCOMPARE(titles(), QStringList({ "new", "middle", "old" }));
    QCOMPARE(inserts.count(), 1);
    QCOMPARE(resets.count(), 0);
}

void tst_InstalledListFilter::favoritesTab_removesAnUnfavoritedItem()
{
    setFavorite("old", true);
    setFavorite("new", true);
    m_filter->showFavorites();
    QCOMPARE(titles(), QStringList({ "new", "old" }));

    QSignalSpy resets(m_filter.get(), &QAbstractItemModel::modelReset);
    setFavorite("new", false);
    QCOMPARE(titles(), QStringList({ "old" }));
    QCOMPARE(resets.count(), 0);
}

void tst_InstalledListFilter::sourceRows_insertAndRemoveKeepTheMapping()
{
    auto* item = new QStandardItem();
    item->setData("newest", roleOf(Role::Title));
    item->setData(QDate(2026, 1, 9).startOfDay(), roleOf(Role::LastModified));
    m_source->insertRow(0, item);
    QCOMPARE(titles(), QStringList({ "newest", "new", "middle", "old" }));

    m_source->removeRow(sourceRowOf("middle"));
    QCOMPARE(titles(), QStringList({ "newest", "new", "old" }));

    // The rows after the removed one must still map to the right source rows.
    setFavorite("old", true);
    QCOMPARE(titles(), QStringList({ "old", "newest", "new" }));
}

void tst_InstalledListFilter::sourceReset_rebuildsTheList()
{
    m_source->clear();
    QCOMPARE(m_filter->rowCount(), 0);

    addItem("first", 1);
    addItem("second", 2);
    QCOMPARE(titles(), QStringList({ "second", "first" }));
}

QTEST_GUILESS_MAIN(tst_InstalledListFilter)

#include "tst_installedlistfilter.moc"
