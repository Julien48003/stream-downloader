#pragma once

#include <QDateTime>
#include <QString>

namespace ytd::Formatting {

/// Human readable byte count using French units (o, Ko, Mo, Go, To).
QString bytes(qint64 value);

/// Human readable throughput, for example "1,2 Mo/s".
QString speed(double bytesPerSecond);

/// Duration such as "4 min 12 s" or "1 h 05 min".
QString duration(double seconds);

/// Remaining time; a negative or unknown value renders as an em dash.
QString eta(double seconds);

/// Transfer percentage; unknown total renders as an em dash.
QString percent(qint64 completed, qint64 total);

/// Date and time formatted for the French interface.
QString dateTime(const QDateTime& value);

} // namespace ytd::Formatting
