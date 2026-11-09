// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "ScreenPlayCore/projectfile.h"
#include "ownworkshopcopy.h"

using ScreenPlayWorkshop::OwnWorkshopCopy;

class TestOwnWorkshopCopy : public QObject {
    Q_OBJECT

private slots:
    void find_matchesOwnFolderOnly();
    void find_handlesIdStoredAsNumber();
    void find_nothingForInvalidId();
    void readMetadata_addsTypeTagAndPreview();
    void writeMetadata_keepsTypeOutOfTagsAndSkipsEmptyValues();
    void create_makesAnEditableCopyAndLeavesTheDownloadAlone();
    void create_failedCopyLeavesNothingBehind();
    void compareWithDownload_marksAddedChangedAndRemoved();
    void hasChanges_findsEveryKindOfChange();
    void findAll_mapsEveryOwnCopy();

private:
    static void writeProject(const QString& folder, const QJsonObject& project);
    static QJsonObject readProject(const QString& folder);
    static void writeFile(const QString& path, const QByteArray& content);
};

void TestOwnWorkshopCopy::writeProject(const QString& folder, const QJsonObject& project)
{
    QVERIFY(QDir().mkpath(folder));
    QFile file(folder + "/project.json");
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(project).toJson());
}

QJsonObject TestOwnWorkshopCopy::readProject(const QString& folder)
{
    QFile file(folder + "/project.json");
    if (!file.open(QIODevice::ReadOnly))
        return { };
    return QJsonDocument::fromJson(file.readAll()).object();
}

void TestOwnWorkshopCopy::find_matchesOwnFolderOnly()
{
    QTemporaryDir root;
    writeProject(root.path() + "/04112026163000", { { "workshopid", "2968713114" } });
    writeProject(root.path() + "/05112026163000", { { "workshopid", "111" } });
    writeProject(root.path() + "/06112026163000", { { "title", "not published" } });
    writeProject(root.path() + "/444", { { "workshopid", "444" } });
    writeProject(root.path() + "/07112026163000.copying", { { "workshopid", "333" } });

    QCOMPARE(OwnWorkshopCopy::find(root.path(), QVariant::fromValue<quint64>(2968713114)), root.path() + "/04112026163000");
    QVERIFY(OwnWorkshopCopy::find(root.path(), QVariant::fromValue<quint64>(222)).isEmpty());
    QVERIFY(OwnWorkshopCopy::find(root.path(), QVariant::fromValue<quint64>(333)).isEmpty());
    QVERIFY(OwnWorkshopCopy::find(root.path(), QVariant::fromValue<quint64>(444)).isEmpty());
}

void TestOwnWorkshopCopy::find_handlesIdStoredAsNumber()
{
    QTemporaryDir root;
    writeProject(root.path() + "/04112026163000", { { "workshopid", qint64(2968713114) } });
    QCOMPARE(OwnWorkshopCopy::find(root.path(), QString("2968713114")), root.path() + "/04112026163000");
}

void TestOwnWorkshopCopy::find_nothingForInvalidId()
{
    QTemporaryDir root;
    writeProject(root.path() + "/04112026163000", { { "title", "no id" } });
    QVERIFY(OwnWorkshopCopy::find(root.path(), QVariant::fromValue<quint64>(0)).isEmpty());
    QVERIFY(OwnWorkshopCopy::find(QString(), QVariant::fromValue<quint64>(1)).isEmpty());
}

void TestOwnWorkshopCopy::readMetadata_addsTypeTagAndPreview()
{
    QTemporaryDir root;
    writeProject(root.path(), { { "title", "T" }, { "description", "D" }, { "preview", "preview.jpg" }, { "type", "videoWallpaper" }, { "tags", QJsonArray { "Nature" } } });

    const auto metadata = OwnWorkshopCopy::readMetadata(root.path());
    QVERIFY(metadata.has_value());
    QCOMPARE(metadata->title, QString("T"));
    QCOMPARE(metadata->description, QString("D"));
    QCOMPARE(metadata->tags, QStringList({ "Nature", "videoWallpaper" }));
    QCOMPARE(metadata->previewPath, root.path() + "/preview.jpg");
}

void TestOwnWorkshopCopy::writeMetadata_keepsTypeOutOfTagsAndSkipsEmptyValues()
{
    QTemporaryDir root;
    writeProject(root.path(), { { "title", "T" }, { "description", "D" }, { "type", "videoWallpaper" }, { "file", "a.mp4" } });

    QVERIFY(OwnWorkshopCopy::writeMetadata(root.path(), "New", QString(), { "Nature", "videoWallpaper" }));
    const QJsonObject project = readProject(root.path());
    QCOMPARE(project.value("title").toString(), QString("New"));
    QCOMPARE(project.value("description").toString(), QString("D"));
    QCOMPARE(project.value("file").toString(), QString("a.mp4"));
    const QJsonArray expectedTags { "Nature" };
    QCOMPARE(project.value("tags").toArray(), expectedTags);
}

void TestOwnWorkshopCopy::create_makesAnEditableCopyAndLeavesTheDownloadAlone()
{
    QTemporaryDir steam;
    QTemporaryDir content;
    const QString download = steam.path() + "/2968713114";
    writeProject(download, { { "title", "Old" }, { "type", "videoWallpaper" }, { "file", "a.mp4" } });
    QFile video(download + "/a.mp4");
    QVERIFY(video.open(QIODevice::WriteOnly));
    video.write("video");
    video.close();
    QVERIFY(QDir().mkpath(content.path() + "/01012020000000.copying"));

    const QString id("2968713114");
    const auto copy = OwnWorkshopCopy::create(download, content.path(), id, "Page title", "Page text", { "Nature", "videoWallpaper" });
    QVERIFY(copy.has_value());

    QVERIFY(QFile::exists(*copy + "/a.mp4"));
    const QJsonObject project = readProject(*copy);
    QCOMPARE(project.value("workshopid").toString(), id);
    QCOMPARE(project.value("title").toString(), QString("Page title"));
    const QJsonArray expectedTags { "Nature" };
    QCOMPARE(project.value("tags").toArray(), expectedTags);

    QVERIFY(!ScreenPlay::ProjectFile::isSteamDownloadFolder(QFileInfo(*copy).fileName(), id));
    QCOMPARE(OwnWorkshopCopy::find(content.path(), id), *copy);
    QCOMPARE(readProject(download).value("title").toString(), QString("Old"));
    QVERIFY(!QDir(content.path() + "/01012020000000.copying").exists());
}

void TestOwnWorkshopCopy::create_failedCopyLeavesNothingBehind()
{
    QTemporaryDir steam;
    QTemporaryDir content;
    QVERIFY(!OwnWorkshopCopy::create(steam.path() + "/missing", content.path(), QString("1"), QString(), QString(), { }).has_value());
    QVERIFY(!OwnWorkshopCopy::create(steam.path(), content.path(), QString("1"), QString(), QString(), { }).has_value());
    QVERIFY(QDir(content.path()).isEmpty());
}

void TestOwnWorkshopCopy::writeFile(const QString& path, const QByteArray& content)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).path()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

void TestOwnWorkshopCopy::compareWithDownload_marksAddedChangedAndRemoved()
{
    QTemporaryDir root;
    const QString own = root.path() + "/own";
    const QString download = root.path() + "/download";
    writeFile(own + "/main.qml", "same");
    writeFile(download + "/main.qml", "same");
    writeFile(own + "/preview.jpg", "new");
    writeFile(download + "/preview.jpg", "old");
    writeFile(own + "/assets/new.png", "added");
    writeFile(download + "/old.txt", "removed!");

    QMap<QString, QString> changes;
    for (const QVariant& entry : OwnWorkshopCopy::compareWithDownload(own, download)) {
        const auto map = entry.toMap();
        changes.insert(map["name"].toString(), map["change"].toString());
        if (map["name"] == "old.txt")
            QCOMPARE(map["size"].toLongLong(), 8);
    }

    QCOMPARE(changes.size(), 4);
    QCOMPARE(changes["main.qml"], "unchanged");
    QCOMPARE(changes["preview.jpg"], "changed");
    QCOMPARE(changes["assets/new.png"], "added");
    QCOMPARE(changes["old.txt"], "removed");
}

void TestOwnWorkshopCopy::hasChanges_findsEveryKindOfChange()
{
    QTemporaryDir root;
    const QString own = root.path() + "/own";
    const QString download = root.path() + "/download";
    writeFile(own + "/main.qml", "same");
    writeFile(download + "/main.qml", "same");
    QVERIFY(!OwnWorkshopCopy::hasChanges(own, download));

    writeFile(own + "/main.qml", "sam3");
    QVERIFY(OwnWorkshopCopy::hasChanges(own, download));
    writeFile(own + "/main.qml", "same");

    writeFile(own + "/assets/new.png", "added");
    QVERIFY(OwnWorkshopCopy::hasChanges(own, download));
    QVERIFY(QFile::remove(own + "/assets/new.png"));

    writeFile(download + "/old.txt", "removed");
    QVERIFY(OwnWorkshopCopy::hasChanges(own, download));
}

void TestOwnWorkshopCopy::findAll_mapsEveryOwnCopy()
{
    QTemporaryDir root;
    writeProject(root.path() + "/04112026163000", { { "workshopid", "2968713114" } });
    writeProject(root.path() + "/05112026163000", { { "workshopid", "111" } });
    writeProject(root.path() + "/06112026163000", { { "title", "not published" } });
    writeProject(root.path() + "/444", { { "workshopid", "444" } });
    writeProject(root.path() + "/07112026163000.copying", { { "workshopid", "333" } });

    const QHash<quint64, QString> copies = OwnWorkshopCopy::findAll(root.path());
    QCOMPARE(copies.size(), 2);
    QCOMPARE(copies.value(2968713114), root.path() + "/04112026163000");
    QCOMPARE(copies.value(111), root.path() + "/05112026163000");
}

QTEST_MAIN(TestOwnWorkshopCopy)

#include "tst_ownworkshopcopy.moc"
