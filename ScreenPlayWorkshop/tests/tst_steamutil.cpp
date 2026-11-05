// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include <QStandardPaths>
#include <QtTest>

#include "steam/steam_api.h"
#include "steamutil.h"

using ScreenPlayWorkshop::SteamUtil;

// Never reaches a real unsubscribe: this runs against the developer's account.
class TestSteamUtil : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void disabledUnderTestMode()
    {
        QVERIFY(!SteamUtil().enabled());
    }

    void disabledDoesNotLoadSteam()
    {
        SteamUtil util;
        util.setEnabled(false);
        QVERIFY(!util.unsubscribe(QVariant::fromValue<quint64>(1)));
        QCOMPARE(SteamAPI_GetHSteamUser(), 0);
    }

    void invalidIdDoesNotLoadSteam()
    {
        SteamUtil util;
        util.setEnabled(true);
        QVERIFY(!util.unsubscribe(QVariant::fromValue<quint64>(0)));
        QCOMPARE(SteamAPI_GetHSteamUser(), 0);
    }

    void steamStaysLoadedUntilTheLastRelease()
    {
        if (!SteamUtil::acquireSteam())
            QSKIP("Steam is not running");
        QVERIFY(SteamAPI_GetHSteamUser() != 0);

        QVERIFY(SteamUtil::acquireSteam());
        SteamUtil::releaseSteam();
        QVERIFY(SteamAPI_GetHSteamUser() != 0);

        SteamUtil::releaseSteam();
        QCOMPARE(SteamAPI_GetHSteamUser(), 0);
    }
};

QTEST_GUILESS_MAIN(TestSteamUtil)

#include "tst_steamutil.moc"
