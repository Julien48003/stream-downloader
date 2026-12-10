#include "ytdownloader/core/ErrorUtils.h"

#include <QNetworkReply>
#include <QRegularExpression>
#include <QStringList>

namespace ytd::ErrorUtils {

QString stripAnsi(const QString& text)
{
    static const QRegularExpression ansi(
        QStringLiteral("\\x1B\\[[0-9;?]*[ -/]*[@-~]"));
    QString cleaned = text;
    cleaned.remove(ansi);
    return cleaned;
}

QString lastMeaningfulLine(const QString& text)
{
    const QString cleaned = stripAnsi(text);
    const QStringList lines = cleaned.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
                                            Qt::SkipEmptyParts);
    for (int index = lines.size() - 1; index >= 0; --index) {
        const QString line = lines.at(index).trimmed();
        if (!line.isEmpty())
            return line;
    }
    return {};
}

QString friendlyYtDlpError(const QString& rawError)
{
    QString cleaned = stripAnsi(rawError).trimmed();
    cleaned.remove(QRegularExpression(QStringLiteral("\\[debug\\] [^\\r\\n]*")));

    const QString lower = cleaned.toLower();

    auto contains = [&lower](const char* text) {
        return lower.contains(QString::fromLatin1(text));
    };

    if (contains("private video") || contains("this video is private"))
        return QStringLiteral("This video is private. Downloading is not authorized.");
    if (contains("sign in to confirm") || contains("confirm you’re not a bot")
        || contains("confirm you're not a bot")) {
        return QStringLiteral(
            "The platform requires identity verification. "
            "Stream Downloader does not bypass these restrictions.");
    }
    if (contains("age-restricted") || contains("age restricted")
        || contains("inappropriate for some users")) {
        return QStringLiteral(
            "This video has an age restriction. "
            "Sign in on the source website if you are authorized to do so.");
    }
    if (contains("not currently live") || contains("channel is offline")
        || contains("this channel is offline")) {
        return QStringLiteral(
            "This channel is offline. Start a live recording while the channel is live, "
            "or use a VOD/clip address.");
    }
    if (contains("video unavailable") || contains("this video is unavailable")) {
        return QStringLiteral(
            "The content is unavailable. It may have been removed or may not be "
            "accessible from your country.");
    }
    if (contains("members-only") || contains("members only") || contains("join this channel")) {
        return QStringLiteral("This content is restricted to channel members.");
    }
    if (contains("unsupported url")) {
        return QStringLiteral(
            "This address is not supported by the analysis engine. "
            "Check that it is a valid video link.");
    }
    if (contains("is not a valid url")) {
        return QStringLiteral("The supplied address is not valid.");
    }
    if (contains("http error 404") || contains("not found")) {
        return QStringLiteral("The content could not be found (error 404).");
    }
    if (contains("http error 403") || contains("forbidden")) {
        return QStringLiteral(
            "The server denied access to the content (error 403). "
            "Check that you are authorized to download it.");
    }
    if (contains("timed out") || contains("timeout")) {
        return QStringLiteral(
            "The server is not responding. Check your Internet connection and try again.");
    }
    if (contains("unable to download webpage") || contains("name or service not known")
        || contains("failed to resolve") || contains("getaddrinfo")) {
        return QStringLiteral(
            "The server could not be reached. Check your Internet connection and the address.");
    }
    if (contains("ssl") || contains("certificate")) {
        return QStringLiteral(
            "The secure connection to the server failed. "
            "Check your system date and your connection.");
    }
    if (contains("ffmpeg") && (contains("not found") || contains("not installed")
                               || contains("not available"))) {
        return QStringLiteral(
            "The ffmpeg component is missing. It is required to merge the video "
            "and audio streams. See Tools > Check Components.");
    }
    if (contains("permission denied") || contains("access is denied")) {
        return QStringLiteral(
            "Windows denied write access to the destination folder. "
            "Choose another folder or check the permissions.");
    }
    if (contains("no space left") || contains("disk full")) {
        return QStringLiteral("There is not enough disk space to finish the download.");
    }
    if (contains("drm") || contains("protected")) {
        return QStringLiteral(
            "The content is protected. Stream Downloader does not bypass DRM protection.");
    }
    if (contains("playlist")) {
        return QStringLiteral(
            "Playlists are not supported. Use the address of a single video.");
    }

    QString line = lastMeaningfulLine(cleaned);
    line.remove(QRegularExpression(QStringLiteral("^ERROR:\\s*"), QRegularExpression::CaseInsensitiveOption));
    if (line.size() > 280)
        line = line.left(277) + QStringLiteral("...");
    if (line.isEmpty())
        return QStringLiteral("The download engine reported an unknown error.");
    return QStringLiteral("The download failed: %1").arg(line);
}

QString friendlyNetworkError(QNetworkReply* reply)
{
    if (!reply)
        return QStringLiteral("Unknown network error.");

    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    switch (reply->error()) {
    case QNetworkReply::NoError:
        break;
    case QNetworkReply::ConnectionRefusedError:
        return QStringLiteral("The server refused the connection.");
    case QNetworkReply::RemoteHostClosedError:
        return QStringLiteral("The server closed the connection unexpectedly.");
    case QNetworkReply::HostNotFoundError:
        return QStringLiteral("The server could not be found. Check the address and your connection.");
    case QNetworkReply::TimeoutError:
        return QStringLiteral("The connection timed out. Check your Internet connection.");
    case QNetworkReply::SslHandshakeFailedError:
        return QStringLiteral("The secure (TLS) connection to the server failed.");
    case QNetworkReply::ContentNotFoundError:
        return QStringLiteral("The file could not be found on the server (error 404).");
    case QNetworkReply::ContentAccessDenied:
        return QStringLiteral("The server denied access to the file (error 403).");
    case QNetworkReply::AuthenticationRequiredError:
        return QStringLiteral("The server requires authentication.");
    case QNetworkReply::OperationCanceledError:
        return QStringLiteral("The download was interrupted.");
    case QNetworkReply::TemporaryNetworkFailureError:
        return QStringLiteral("The connection was temporarily lost. You can resume the task.");
    case QNetworkReply::NetworkSessionFailedError:
        return QStringLiteral("No network connection is available.");
    case QNetworkReply::ProxyAuthenticationRequiredError:
        return QStringLiteral("The proxy requires authentication.");
    case QNetworkReply::ServiceUnavailableError:
        return QStringLiteral("The service is temporarily unavailable (error 503).");
    case QNetworkReply::InternalServerError:
        return QStringLiteral("The server encountered an internal error (error 500).");
    case QNetworkReply::TooManyRedirectsError:
        return QStringLiteral("Too many redirects were detected.");
    case QNetworkReply::InsecureRedirectError:
        return QStringLiteral("The redirect to an insecure connection was blocked.");
    default:
        break;
    }

    QString detail = reply->errorString().trimmed();
    if (detail.isEmpty())
        detail = QStringLiteral("unknown error");
    if (httpStatus > 0)
        return QStringLiteral("Network error (HTTP %1): %2").arg(httpStatus).arg(detail);
    return QStringLiteral("Network error: %1").arg(detail);
}

} // namespace ytd::ErrorUtils
