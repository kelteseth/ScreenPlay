// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlay/installedcontentmigrator.h"
#include "ScreenPlayCore/projectfile.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace ScreenPlay;

class TestInstalledContentMigrator : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void steamDownloadFolder_data();
    void steamDownloadFolder();
    void movesOwnItemsAndKeepsDownloads();
    void keepsItemIfTargetExists();
    void copyThenRemoveKeepsSubfolders();
    void rewritesProfilePaths();
    void rewriteKeepsPathsOfItemsNotMoved();
    void reportsProgress();
    void stoppedCopyKeepsSource();

private:
    struct Moved {
        int moved = 0;
        int failed = 0;
    };
    Moved migrate();
    void writeItem(const QString& folder, const QByteArray& json = R"({"title":"t"})");
    void writeProfiles(const QJsonObject& profiles);
    QJsonObject readProfiles() const;

    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_workshop;
    QString m_user;
    QString m_profiles;
};

void TestInstalledContentMigrator::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_workshop = m_dir->path() + "/workshop";
    m_user = m_dir->path() + "/user";
    m_profiles = m_dir->path() + "/profiles.json";
    QVERIFY(QDir().mkpath(m_workshop));
}

void TestInstalledContentMigrator::cleanup()
{
    m_dir.reset();
}

TestInstalledContentMigrator::Moved TestInstalledContentMigrator::migrate()
{
    InstalledContentMigrator migrator;
    QSignalSpy finished(&migrator, &InstalledContentMigrator::finished);
    migrator.start(m_workshop, m_user, m_profiles);
    if (!finished.wait(10000))
        return { -1, -1 };
    return { finished.at(0).at(0).toInt(), finished.at(0).at(1).toInt() };
}

void TestInstalledContentMigrator::writeItem(const QString& folder, const QByteArray& json)
{
    QVERIFY(QDir().mkpath(folder));
    QFile file(folder + "/project.json");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(json);
}

void TestInstalledContentMigrator::writeProfiles(const QJsonObject& profiles)
{
    QFile file(m_profiles);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(profiles).toJson());
}

QJsonObject TestInstalledContentMigrator::readProfiles() const
{
    QFile file(m_profiles);
    if (!file.open(QIODevice::ReadOnly))
        return { };
    return QJsonDocument::fromJson(file.readAll()).object();
}

void TestInstalledContentMigrator::steamDownloadFolder_data()
{
    QTest::addColumn<QString>("folder");
    QTest::addColumn<QVariant>("id");
    QTest::addColumn<bool>("expected");

    QTest::newRow("download with id") << "2968713114" << QVariant("2968713114") << true;
    QTest::newRow("download without id") << "2968713114" << QVariant(0) << true;
    QTest::newRow("uploaded Create folder") << "04112026163000" << QVariant("2968713114") << false;
    QTest::newRow("Create folder") << "04112026163000" << QVariant(0) << false;
    QTest::newRow("uploaded wizard folder") << "2026_11_04_163000" << QVariant("2968713114") << false;
    QTest::newRow("example copy") << "wallpaper_qml_aurora" << QVariant(0) << false;
    QTest::newRow("empty") << "" << QVariant(0) << false;
}

void TestInstalledContentMigrator::steamDownloadFolder()
{
    QFETCH(QString, folder);
    QFETCH(QVariant, id);
    QFETCH(bool, expected);
    QCOMPARE(ProjectFile::isSteamDownloadFolder(folder, id), expected);
}

void TestInstalledContentMigrator::movesOwnItemsAndKeepsDownloads()
{
    writeItem(m_workshop + "/2968713114", R"({"workshopid":"2968713114"})");
    writeItem(m_workshop + "/04112026163000", R"({"workshopid":"111"})");
    writeItem(m_workshop + "/2026_11_04_163000");

    const Moved result = migrate();

    QCOMPARE(result.moved, 2);
    QCOMPARE(result.failed, 0);
    QVERIFY(QFile::exists(m_workshop + "/2968713114/project.json"));
    QVERIFY(!QFile::exists(m_user + "/2968713114"));
    QVERIFY(QFile::exists(m_user + "/04112026163000/project.json"));
    QVERIFY(QFile::exists(m_user + "/2026_11_04_163000/project.json"));
    QVERIFY(!QFile::exists(m_workshop + "/04112026163000"));
}

void TestInstalledContentMigrator::keepsItemIfTargetExists()
{
    writeItem(m_workshop + "/mine", R"({"title":"old"})");
    writeItem(m_user + "/mine", R"({"title":"new"})");

    const Moved result = migrate();

    QCOMPARE(result.moved, 0);
    QCOMPARE(result.failed, 1);
    QVERIFY(QFile::exists(m_workshop + "/mine/project.json"));
    QFile kept(m_user + "/mine/project.json");
    QVERIFY(kept.open(QIODevice::ReadOnly));
    QVERIFY(kept.readAll().contains("new"));
}

void TestInstalledContentMigrator::copyThenRemoveKeepsSubfolders()
{
    const QString source = m_workshop + "/mine";
    writeItem(source);
    writeItem(source + "/assets/deep");
    QVERIFY(QDir().mkpath(m_user));

    QVERIFY(InstalledContentMigrator::copyThenRemoveFolder(source, m_user + "/mine"));

    QVERIFY(QFile::exists(m_user + "/mine/project.json"));
    QVERIFY(QFile::exists(m_user + "/mine/assets/deep/project.json"));
    QVERIFY(!QFile::exists(m_user + "/mine.moving"));
    QVERIFY(!QFile::exists(source));
}

void TestInstalledContentMigrator::rewritesProfilePaths()
{
    writeItem(m_workshop + "/mine");
    writeProfiles({ { "profiles", QJsonArray { QJsonObject { { "absolutePath", m_workshop + "/mine" } } } } });

    migrate();

    const QJsonObject entry = readProfiles().value("profiles").toArray().first().toObject();
    QCOMPARE(entry.value("absolutePath").toString(), m_user + "/mine");
}

void TestInstalledContentMigrator::rewriteKeepsPathsOfItemsNotMoved()
{
    writeItem(m_workshop + "/2968713114");
    const QString other = m_dir->path() + "/elsewhere/item";
    writeProfiles({ { "download", m_workshop + "/2968713114" }, { "other", other }, { "version", 3 } });

    migrate();

    const QJsonObject profiles = readProfiles();
    QCOMPARE(profiles.value("download").toString(), m_workshop + "/2968713114");
    QCOMPARE(profiles.value("other").toString(), other);
    QCOMPARE(profiles.value("version").toInt(), 3);
}

void TestInstalledContentMigrator::reportsProgress()
{
    writeItem(m_workshop + "/first");
    writeItem(m_workshop + "/second");

    InstalledContentMigrator migrator;
    QSignalSpy finished(&migrator, &InstalledContentMigrator::finished);
    QSignalSpy running(&migrator, &InstalledContentMigrator::runningChanged);
    migrator.start(m_workshop, m_user, m_profiles);
    QVERIFY(migrator.running());
    QVERIFY(finished.wait(10000));

    QVERIFY(!migrator.running());
    QCOMPARE(running.count(), 2);
    QTRY_COMPARE(migrator.progress(), 1.0);
    QCOMPARE(migrator.currentItem(), QString("second"));
}

void TestInstalledContentMigrator::stoppedCopyKeepsSource()
{
    const QString source = m_workshop + "/mine";
    writeItem(source);
    QVERIFY(QDir().mkpath(m_user));

    QVERIFY(!InstalledContentMigrator::copyThenRemoveFolder(source, m_user + "/mine", [](qint64) { return false; }));

    QVERIFY(QFile::exists(source + "/project.json"));
    QVERIFY(!QFile::exists(m_user + "/mine"));
    QVERIFY(!QFile::exists(m_user + "/mine.moving"));
}

QTEST_GUILESS_MAIN(TestInstalledContentMigrator)

#include "tst_installedcontentmigrator.moc"
