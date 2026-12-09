#include "ytdownloader/core/HistoryStore.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace ytd;

class TestHistory : public QObject {
    Q_OBJECT
private slots:
    void addSaveLoad();
    void malformedFile();
    void capAndClear();
};

namespace {

HistoryEntry makeEntry(const QString& title, const QDateTime& date, bool success = true)
{
    HistoryEntry entry;
    entry.title = title;
    entry.url = QStringLiteral("https://example.test/%1").arg(title);
    entry.filePath = QStringLiteral("C:/downloads/%1.mp4").arg(title);
    entry.format = QStringLiteral("MP4");
    entry.quality = QStringLiteral("1080p");
    entry.stateText = success ? QStringLiteral("Completed") : QStringLiteral("Failed");
    entry.totalBytes = 1024 * 1024;
    entry.success = success;
    entry.completedAt = date;
    return entry;
}

} // namespace

void TestHistory::addSaveLoad()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("history.json"));

    HistoryStore history(path);
    QVERIFY(history.load());
    QVERIFY(history.entries().isEmpty());

    const QDateTime first(QDate(2026, 1, 2), QTime(10, 0));
    const QDateTime second(QDate(2026, 1, 3), QTime(11, 30));
    history.addEntry(makeEntry(QStringLiteral("one"), first));
    history.addEntry(makeEntry(QStringLiteral("two"), second, false));
    QCOMPARE(history.entries().size(), 2);
    QCOMPARE(history.entries().at(0).title, QStringLiteral("two"));
    QVERIFY(history.save());

    HistoryStore loaded(path);
    QVERIFY(loaded.load());
    QCOMPARE(loaded.entries().size(), 2);
    QCOMPARE(loaded.entries().at(0).title, QStringLiteral("two"));
    QVERIFY(!loaded.entries().at(0).success);
    QCOMPARE(loaded.entries().at(0).completedAt, second);
    QCOMPARE(loaded.entries().at(1).title, QStringLiteral("one"));
    QCOMPARE(loaded.entries().at(1).totalBytes, 1024LL * 1024);
}

void TestHistory::malformedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("history.json"));

    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{ not json");
    file.close();

    HistoryStore history(path);
    QVERIFY(!history.load());
    QVERIFY(history.entries().isEmpty());
    QVERIFY(QFile::exists(path + QStringLiteral(".corrupt")));
}

void TestHistory::capAndClear()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("history.json"));

    HistoryStore history(path);
    history.setMaxEntries(10);
    for (int index = 0; index < 25; ++index) {
        history.addEntry(makeEntry(QStringLiteral("entree-%1").arg(index),
                                   QDateTime::currentDateTime().addSecs(index)));
    }
    QCOMPARE(history.entries().size(), 10);
    QCOMPARE(history.entries().first().title, QStringLiteral("entree-24"));
    QVERIFY(history.save());

    history.clear();
    QVERIFY(history.entries().isEmpty());
    QVERIFY(history.save());

    HistoryStore reloaded(path);
    QVERIFY(reloaded.load());
    QVERIFY(reloaded.entries().isEmpty());
}

QTEST_GUILESS_MAIN(TestHistory)
#include "test_history.moc"
