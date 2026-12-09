#include "ytdownloader/core/Formatting.h"

#include <QLocale>
#include <QtMath>

namespace ytd::Formatting {
namespace {

QString decimal(double value, int decimals)
{
    return QString::number(value, 'f', decimals);
}

QString unitBytes(double value, const QString& unit, int decimals)
{
    return decimal(value, decimals) + QLatin1Char(' ') + unit;
}

} // namespace

QString bytes(qint64 value)
{
    if (value < 0)
        return QStringLiteral("—");

    static const struct {
        double factor;
        const char* unit;
    } units[] = {
        { 1024.0 * 1024.0 * 1024.0 * 1024.0, "TB" },
        { 1024.0 * 1024.0 * 1024.0,          "GB" },
        { 1024.0 * 1024.0,                   "MB" },
        { 1024.0,                            "KB" }
    };

    const double size = static_cast<double>(value);
    for (const auto& entry : units) {
        if (size >= entry.factor) {
            const double converted = size / entry.factor;
            const int decimals = converted >= 100.0 ? 0 : 1;
            return unitBytes(converted, QString::fromLatin1(entry.unit), decimals);
        }
    }

    return QString::number(value) + QStringLiteral(" B");
}

QString speed(double bytesPerSecond)
{
    if (!qIsFinite(bytesPerSecond) || bytesPerSecond < 0.0)
        return QStringLiteral("—");
    if (bytesPerSecond < 0.5)
        return QStringLiteral("0 B/s");
    return bytes(qRound64(bytesPerSecond)) + QStringLiteral("/s");
}

QString duration(double seconds)
{
    if (!qIsFinite(seconds) || seconds < 0.0)
        return QStringLiteral("—");

    const qint64 total = qRound64(seconds);
    const qint64 hours = total / 3600;
    const qint64 minutes = (total % 3600) / 60;
    const qint64 secs = total % 60;

    if (hours > 0) {
        return QStringLiteral("%1 h %2 min")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'));
    }
    if (minutes > 0) {
        return QStringLiteral("%1 min %2 s")
            .arg(minutes)
            .arg(secs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1 s").arg(secs);
}

QString eta(double seconds)
{
    if (!qIsFinite(seconds) || seconds < 0.0)
        return QStringLiteral("—");
    return duration(seconds);
}

QString percent(qint64 completed, qint64 total)
{
    if (completed < 0 || total <= 0)
        return QStringLiteral("—");

    const double ratio = static_cast<double>(completed) / static_cast<double>(total);
    const int value = qBound(0, qRound(ratio * 100.0), 100);
    return QString::number(value) + QStringLiteral(" %");
}

QString dateTime(const QDateTime& value)
{
    if (!value.isValid())
        return QStringLiteral("—");
    return QLocale(QLocale::English, QLocale::UnitedStates)
        .toString(value.toLocalTime(), QStringLiteral("yyyy-MM-dd HH:mm"));
}

} // namespace ytd::Formatting
