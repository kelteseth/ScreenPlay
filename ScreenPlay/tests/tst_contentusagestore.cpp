// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

#include "ScreenPlay/contentusagestore.h"

using ScreenPlay::ContentUsageStore;

class tst_ContentUsageStore : public QObject {
    Q_OBJECT

private slots:
    void init();
    void favorite_survivesRestart();
    void session_countsPlayTimeAndLastUse();
    void session_survivesAppCrash();
    void session_skipsTimeAsleep();
    void session_onlyCountsTheRecentWindow();
    void session_beginningARunningKeyReplacesIt();
    void heartbeat_doesNotNotify();
    void unusableDatabase_doesNotCrash();

private:
    std::unique_ptr<ContentUsageStore> makeStore();

    static constexpr qint64 START = 1'800'000'000;
    static constexpr qint64 DAY = 24 * 60 * 60;

    std::unique_ptr<QTemporaryDir> m_dir;
    qint64 m_now { START };
};

void tst_ContentUsageStore::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_now = START;
}

std::unique_ptr<ContentUsageStore> tst_ContentUsageStore::makeStore()
{
    return std::make_unique<ContentUsageStore>(m_dir->filePath("usage.sqlite"), [this] { return m_now; });
}

void tst_ContentUsageStore::favorite_survivesRestart()
{
    {
        auto store = makeStore();
        QVERIFY(!store->usage("a").favorite);
        QVERIFY(store->setFavorite("a", true));
        QVERIFY(store->setFavorite("b", true));
        QVERIFY(store->setFavorite("b", false));
    }
    auto store = makeStore();
    QVERIFY(store->usage("a").favorite);
    QVERIFY(!store->usage("b").favorite);
}

void tst_ContentUsageStore::session_countsPlayTimeAndLastUse()
{
    auto store = makeStore();
    store->beginSession("app1", "a");
    QCOMPARE(store->usage("a").lastUsed.toSecsSinceEpoch(), START);

    m_now += 100;
    store->endSession("app1");
    QCOMPARE(store->usage("a").recentSeconds, 100);
    QCOMPARE(store->usage("a").lastUsed.toSecsSinceEpoch(), START + 100);

    store->beginSession("app2", "a");
    m_now += 50;
    store->endSession("app2");
    QCOMPARE(store->usage("a").recentSeconds, 150);
    QVERIFY(!store->usage("other").lastUsed.isValid());
}

void tst_ContentUsageStore::session_survivesAppCrash()
{
    const QString path = m_dir->filePath("usage.sqlite");
    auto store = makeStore();
    store->beginSession("app1", "a");
    m_now += 60;
    store->heartbeat();

    // Copying the files is what a crash leaves behind: the destructor never
    // gets to end the session.
    QTemporaryDir crashDir;
    for (const QString& suffix : { "", "-wal", "-shm" })
        QFile::copy(path + suffix, crashDir.filePath("usage.sqlite") + suffix);
    m_now += 1000;

    ContentUsageStore reopened(crashDir.filePath("usage.sqlite"), [this] { return m_now; });
    QCOMPARE(reopened.usage("a").recentSeconds, 60);
    QCOMPARE(reopened.usage("a").lastUsed.toSecsSinceEpoch(), START + 60);
}

void tst_ContentUsageStore::session_skipsTimeAsleep()
{
    auto store = makeStore();
    store->beginSession("app1", "a");
    m_now += 60;
    store->heartbeat();

    m_now += 8 * 60 * 60;
    store->heartbeat();
    m_now += 60;
    store->heartbeat();
    store->endSession("app1");

    QCOMPARE(store->usage("a").recentSeconds, 120);
}

void tst_ContentUsageStore::session_onlyCountsTheRecentWindow()
{
    {
        auto store = makeStore();
        store->beginSession("app1", "old");
        m_now += 1000;
        store->endSession("app1");

        // Runs from 35 days ago until 25 days ago, so 5 days are in the window.
        store->beginSession("app2", "overlap");
        for (int i = 0; i < 10 * 24 * 60; ++i) {
            m_now += 60;
            store->heartbeat();
        }
        store->endSession("app2");
        const qint64 overlapEnd = m_now;
        m_now = overlapEnd + 25 * DAY;
    }
    auto store = makeStore();
    QCOMPARE(store->usage("old").recentSeconds, 0);
    QVERIFY(store->usage("old").lastUsed.isValid());
    QCOMPARE(store->usage("overlap").recentSeconds, 5 * DAY);
}

void tst_ContentUsageStore::session_beginningARunningKeyReplacesIt()
{
    auto store = makeStore();
    store->beginSession("app1", "a");
    m_now += 30;
    store->beginSession("app1", "b");
    m_now += 40;
    store->endSession("app1");

    QCOMPARE(store->usage("a").recentSeconds, 30);
    QCOMPARE(store->usage("b").recentSeconds, 40);
}

void tst_ContentUsageStore::heartbeat_doesNotNotify()
{
    auto store = makeStore();
    store->beginSession("app1", "a");
    QSignalSpy spy(store.get(), &ContentUsageStore::usageChanged);
    m_now += 60;
    store->heartbeat();
    QCOMPARE(spy.count(), 0);
    store->endSession("app1");
    QCOMPARE(spy.count(), 1);
}

void tst_ContentUsageStore::unusableDatabase_doesNotCrash()
{
    // A folder where the file should be.
    QVERIFY(QDir(m_dir->path()).mkdir("usage.sqlite"));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("Could not open.*"));
    auto store = makeStore();
    QVERIFY(!store->setFavorite("a", true));
    store->beginSession("app1", "a");
    store->heartbeat();
    store->endSession("app1");
    QVERIFY(!store->usage("a").favorite);
}

QTEST_GUILESS_MAIN(tst_ContentUsageStore)

#include "tst_contentusagestore.moc"
