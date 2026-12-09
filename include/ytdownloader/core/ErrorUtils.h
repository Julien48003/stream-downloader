#pragma once

#include <QString>

class QNetworkReply;

namespace ytd::ErrorUtils {

/// Converts a yt-dlp error stream into a short French explanation.
QString friendlyYtDlpError(const QString& rawError);

/// Converts a QNetworkReply into a short French explanation.
QString friendlyNetworkError(QNetworkReply* reply);

/// Removes terminal colour escape sequences.
QString stripAnsi(const QString& text);

/// Last non-empty line of a multi-line diagnostic.
QString lastMeaningfulLine(const QString& text);

} // namespace ytd::ErrorUtils
