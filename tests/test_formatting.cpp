#include "ytdownloader/core/Formatting.h"

#include <QDateTime>
#include <QtTest>

using namespace ytd;

class TestFormatting : public QObject {
    Q_OBJECT
private slots:
    void bytes();
    void speed();
    void duration();
    void percent();
    void dateTime();
};

void TestFormatting::bytes()
{
    QCOMPARE(Formatting::bytes(-1), QStringLiteral("—"));
    QCOMPARE(Formatting::bytes(0), QStringLiteral("0 B"));
    QCOMPARE(Formatting::bytes(1023), QStringLiteral("1023 B"));
    QCOMPARE(Formatting::bytes(1024), QStringLiteral("1.0 KB"));
    QCOMPARE(Formatting::bytes(1536), QStringLiteral("1.5 KB"));
    QCOMPARE(Formatting::bytes(1024 * 1024), QStringLiteral("1.0 MB"));
    QCOMPARE(Formatting::bytes(150LL * 1024 * 1024), QStringLiteral("150 MB"));
    QCOMPARE(Formatting::bytes(3LL * 1024 * 1024 * 1024 / 2), QStringLiteral("1.5 GB"));
    QCOMPARE(Formatting::bytes(1024LL * 1024 * 1024 * 1024), QStringLiteral("1.0 TB"));
}

void TestFormatting::speed()
{
    QCOMPARE(Formatting::speed(-1.0), QStringLiteral("—"));
    QCOMPARE(Formatting::speed(0.0), QStringLiteral("0 B/s"));
    QCOMPARE(Formatting::speed(1024.0), QStringLiteral("1.0 KB/s"));
    QCOMPARE(Formatting::speed(2.5 * 1024 * 1024), QStringLiteral("2.5 MB/s"));
}

void TestFormatting::duration()
{
    QCOMPARE(Formatting::duration(-1.0), QStringLiteral("—"));
    QCOMPARE(Formatting::duration(0.0), QStringLiteral("0 s"));
    QCOMPARE(Formatting::duration(45.0), QStringLiteral("45 s"));
    QCOMPARE(Formatting::duration(65.0), QStringLiteral("1 min 05 s"));
    QCOMPARE(Formatting::duration(3665.0), QStringLiteral("1 h 01 min"));
}

void TestFormatting::percent()
{
    QCOMPARE(Formatting::percent(0, 100), QStringLiteral("0 %"));
    QCOMPARE(Formatting::percent(50, 100), QStringLiteral("50 %"));
    QCOMPARE(Formatting::percent(100, 100), QStringLiteral("100 %"));
    QCOMPARE(Formatting::percent(120, 100), QStringLiteral("100 %"));
    QCOMPARE(Formatting::percent(10, 0), QStringLiteral("—"));
    QCOMPARE(Formatting::percent(-1, 10), QStringLiteral("—"));
}

void TestFormatting::dateTime()
{
    QCOMPARE(Formatting::dateTime(QDateTime()), QStringLiteral("—"));
    const QDateTime value(QDate(2026, 12, 9), QTime(14, 5));
    QCOMPARE(Formatting::dateTime(value), QStringLiteral("2026-12-09 14:05"));
}

QTEST_GUILESS_MAIN(TestFormatting)
#include "test_formatting.moc"
