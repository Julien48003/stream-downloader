#include "ytdownloader/core/UrlValidator.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace ytd;

class TestUrl : public QObject {
    Q_OBJECT
private slots:
    void normalization();
    void validation();
    void directMediaDetection();
    void fileName();
    void sanitize();
    void uniquePath();
    void writableDirectory();
};

void TestUrl::normalization()
{
    QCOMPARE(UrlValidator::normalized(QStringLiteral("  example.com/a  ")),
             QStringLiteral("https://example.com/a"));
    QCOMPARE(UrlValidator::normalized(QStringLiteral("http://example.com")),
             QStringLiteral("http://example.com"));
    QCOMPARE(UrlValidator::normalized(QStringLiteral("//example.com/a")),
             QStringLiteral("https://example.com/a"));
}

void TestUrl::validation()
{
    QVERIFY(UrlValidator::isValidHttpUrl(QStringLiteral("https://www.youtube.com/watch?v=abc")));
    QVERIFY(UrlValidator::isValidHttpUrl(QStringLiteral("example.com/file.mp4")));
    QVERIFY(!UrlValidator::isValidHttpUrl(QStringLiteral("ftp://example.com/file.mp4")));
    QVERIFY(!UrlValidator::isValidHttpUrl(QStringLiteral("https://")));
    QVERIFY(!UrlValidator::isValidHttpUrl(QStringLiteral("   ")));
    QVERIFY(!UrlValidator::isValidHttpUrl(QStringLiteral("javascript:alert(1)")));
}

void TestUrl::directMediaDetection()
{
    QVERIFY(UrlValidator::looksLikeDirectMedia(QStringLiteral("https://x.test/video.MP4?token=1")));
    QVERIFY(UrlValidator::looksLikeDirectMedia(QStringLiteral("https://x.test/audio.m4a")));
    QVERIFY(!UrlValidator::looksLikeDirectMedia(QStringLiteral("https://x.test/page.html")));
    QVERIFY(!UrlValidator::looksLikeDirectMedia(QStringLiteral("https://x.test/watch")));
}

void TestUrl::fileName()
{
    QCOMPARE(UrlValidator::fileNameFromUrl(
                 QStringLiteral("https://x.test/path/video%20final.mp4?x=1")),
             QStringLiteral("video final.mp4"));
    QCOMPARE(UrlValidator::fileNameFromUrl(QStringLiteral("https://x.test/")),
             QStringLiteral("download"));
    QCOMPARE(UrlValidator::fileNameFromUrl(QStringLiteral("https://x.test/a/b/")),
             QStringLiteral("b"));
}

void TestUrl::sanitize()
{
    QCOMPARE(UrlValidator::sanitizeFileName(QStringLiteral("a<b>c:d\"e/f\\g|h?i*j.mp4")),
             QStringLiteral("a_b_c_d_e_f_g_h_i_j.mp4"));
    QVERIFY(UrlValidator::sanitizeFileName(QStringLiteral("CON")).startsWith(QLatin1Char('_')));
    QCOMPARE(UrlValidator::sanitizeFileName(QStringLiteral("name. . .")),
             QStringLiteral("name"));
    QCOMPARE(UrlValidator::sanitizeFileName(QString()), QStringLiteral("download"));
}

void TestUrl::uniquePath()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString first = QDir(directory.path()).filePath(QStringLiteral("video.mp4"));
    QFile file(first);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    const QString second = UrlValidator::uniqueFilePath(directory.path(),
                                                         QStringLiteral("video.mp4"));
    QCOMPARE(second, QDir(directory.path()).filePath(QStringLiteral("video (2).mp4")));

    QFile secondFile(second);
    QVERIFY(secondFile.open(QIODevice::WriteOnly));
    secondFile.close();

    const QString third = UrlValidator::uniqueFilePath(directory.path(),
                                                        QStringLiteral("video.mp4"));
    QCOMPARE(third, QDir(directory.path()).filePath(QStringLiteral("video (3).mp4")));
}

void TestUrl::writableDirectory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString nested = QDir(directory.path()).filePath(QStringLiteral("a/b/c"));
    QVERIFY(UrlValidator::ensureWritableDirectory(nested));
    QVERIFY(QFileInfo(nested).isDir());
    QVERIFY(UrlValidator::isWritableDirectory(nested));
    QVERIFY(!UrlValidator::isWritableDirectory(
        QDir(directory.path()).filePath(QStringLiteral("missing"))));

    const QString blocker = QDir(directory.path()).filePath(QStringLiteral("blocker"));
    QFile file(blocker);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QVERIFY(!UrlValidator::ensureWritableDirectory(blocker + QStringLiteral("/sub")));
}

QTEST_GUILESS_MAIN(TestUrl)
#include "test_url.moc"
