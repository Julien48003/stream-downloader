#include "ytdownloader/core/Settings.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

using namespace ytd;

class TestSettings : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void defaults();
    void roundTrip();
    void clampingAndFallback();
};

void TestSettings::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("StreamDownloaderTests"));
    QCoreApplication::setApplicationName(QStringLiteral("StreamDownloaderTests"));
}

void TestSettings::defaults()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    Settings store(QDir(directory.path()).filePath(QStringLiteral("settings.ini")));
    const SettingsData data = store.load();

    QVERIFY(!data.downloadDirectory.isEmpty());
    QVERIFY(data.downloadDirectory.contains(QStringLiteral("Stream Downloader")));
    QCOMPARE(data.maxConcurrent, 3);
    QVERIFY(!data.openFolderAfterDownload);
    QVERIFY(data.confirmBeforeRemove);
    QVERIFY(data.showToolBar);
    QVERIFY(data.showBottomPanel);
    QVERIFY(!data.compactRows);
}

void TestSettings::roundTrip()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString ini = QDir(directory.path()).filePath(QStringLiteral("settings.ini"));
    const QString downloads = QDir(directory.path()).filePath(QStringLiteral("downloads"));
    QVERIFY(QDir().mkpath(downloads));

    Settings store(ini);
    SettingsData data = store.load();
    data.downloadDirectory = downloads;
    data.maxConcurrent = 6;
    data.openFolderAfterDownload = true;
    data.confirmBeforeRemove = false;
    data.showToolBar = false;
    data.showBottomPanel = false;
    data.compactRows = true;
    data.windowGeometry = QByteArrayLiteral("geometry-test");
    data.tableHeaderState = QByteArrayLiteral("header-test");
    QVERIFY(store.save(data));
    QVERIFY(QFile::exists(ini));

    const SettingsData loaded = Settings(ini).load();
    QCOMPARE(loaded.downloadDirectory, QDir::cleanPath(downloads));
    QCOMPARE(loaded.maxConcurrent, 6);
    QCOMPARE(loaded.openFolderAfterDownload, true);
    QCOMPARE(loaded.confirmBeforeRemove, false);
    QCOMPARE(loaded.showToolBar, false);
    QCOMPARE(loaded.showBottomPanel, false);
    QCOMPARE(loaded.compactRows, true);
    QCOMPARE(loaded.windowGeometry, QByteArrayLiteral("geometry-test"));
    QCOMPARE(loaded.tableHeaderState, QByteArrayLiteral("header-test"));
}

void TestSettings::clampingAndFallback()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString ini = QDir(directory.path()).filePath(QStringLiteral("settings.ini"));

    const QString blocker = QDir(directory.path()).filePath(QStringLiteral("blocker"));
    QFile file(blocker);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    QSettings raw(ini, QSettings::IniFormat);
    raw.setValue(QStringLiteral("general/maxConcurrent"), 99);
    raw.setValue(QStringLiteral("general/downloadDirectory"),
                 blocker + QStringLiteral("/sub"));
    raw.sync();

    const SettingsData data = Settings(ini).load();
    QCOMPARE(data.maxConcurrent, 8);
    QVERIFY(!data.downloadDirectory.startsWith(blocker));
    QVERIFY(QFileInfo(data.downloadDirectory).isDir());

    raw.setValue(QStringLiteral("general/maxConcurrent"), -5);
    raw.sync();
    QCOMPARE(Settings(ini).load().maxConcurrent, 1);
}

QTEST_GUILESS_MAIN(TestSettings)
#include "test_settings.moc"
