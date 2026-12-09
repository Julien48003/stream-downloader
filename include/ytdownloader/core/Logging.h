#pragma once

#include <QString>

namespace ytd::Logging {

/// Location of the application log file.
QString defaultLogPath();

/// Directory containing the log file.
QString logDirectory();

/// Installs a rotating file logger. Safe to call once at startup.
bool install(const QString& logFilePath = defaultLogPath());

void info(const QString& message);
void warning(const QString& message);
void critical(const QString& message);

} // namespace ytd::Logging
