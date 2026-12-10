#include "ytdownloader/core/HttpDownloadEngine.h"

#include "ytdownloader/core/ErrorUtils.h"
#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/UrlValidator.h"

#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

namespace ytd {
namespace {

QString headerValue(const QByteArray& value)
{
    return QString::fromUtf8(value).trimmed();
}

QString decodeContentDisposition(const QString& value)
{
    if (value.isEmpty())
        return {};

    static const QRegularExpression utf8Name(
        QStringLiteral("filename\\*\\s*=\\s*UTF-8''([^;]+)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch utf8Match = utf8Name.match(value);
    if (utf8Match.hasMatch()) {
        return QUrl::fromPercentEncoding(utf8Match.captured(1).trimmed().toUtf8());
    }

    static const QRegularExpression plainName(
        QStringLiteral("filename\\s*=\\s*\"?([^\";]+)\"?"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = plainName.match(value);
    if (match.hasMatch())
        return match.captured(1).trimmed();

    return {};
}

} // namespace

HttpDownloadEngine::HttpDownloadEngine(DownloadRequest request, QObject* parent)
    : DownloadEngine(parent)
    , m_request(std::move(request))
    , m_network(new QNetworkAccessManager(this))
{
}

HttpDownloadEngine::~HttpDownloadEngine()
{
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
    if (m_file.isOpen()) {
        m_file.flush();
        m_file.close();
    }
}

void HttpDownloadEngine::start()
{
    if (m_done)
        return;

    if (!UrlValidator::ensureWritableDirectory(m_request.targetDirectory)) {
        m_done = true;
        fail(QStringLiteral("The destination folder is missing or read-only: %1")
                 .arg(m_request.targetDirectory));
        return;
    }
    if (!UrlValidator::ensureWritableDirectory(m_request.tempDirectory)) {
        m_done = true;
        fail(QStringLiteral("The working folder could not be created: %1")
                 .arg(m_request.tempDirectory));
        return;
    }

    m_partPath = QDir(m_request.tempDirectory).filePath(QStringLiteral("download.part"));
    m_file.setFileName(m_partPath);
    if (!m_file.open(QIODevice::ReadWrite)) {
        m_done = true;
        fail(QStringLiteral("Could not open the partial file: %1")
                 .arg(m_file.errorString()));
        return;
    }

    m_offset = m_file.size();
    m_file.seek(m_offset);
    m_receivedBytes = m_offset;
    m_lastSampleBytes = m_offset;
    m_sampleClock.start();

    QNetworkRequest request{QUrl(m_request.url)};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         static_cast<int>(QNetworkRequest::NoLessSafeRedirectPolicy));
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("StreamDownloader/%1 (Windows 11; +https://github.com/Julien48003/yt-downloader)")
                          .arg(QStringLiteral(YTD_VERSION)));
    request.setRawHeader("Accept", "*/*");
    request.setRawHeader("Accept-Encoding", "identity");
    if (m_offset > 0)
        request.setRawHeader("Range", QByteArray("bytes=") + QByteArray::number(m_offset) + "-");
    request.setTransferTimeout(60000);

    m_reply = m_network->get(request);

    connect(m_reply, &QNetworkReply::metaDataChanged, this, &HttpDownloadEngine::handleMetadata);
    connect(m_reply, &QNetworkReply::readyRead, this, &HttpDownloadEngine::handleReadyRead);
    connect(m_reply, &QNetworkReply::downloadProgress,
            this, &HttpDownloadEngine::handleDownloadProgress);
    connect(m_reply, &QNetworkReply::finished, this, &HttpDownloadEngine::handleFinished);

    emit started();
    emit stageChanged(QStringLiteral("Connecting to the server…"));
}

void HttpDownloadEngine::handleMetadata()
{
    if (!m_reply)
        return;

    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QVariant lengthHeader = m_reply->header(QNetworkRequest::ContentLengthHeader);
    const qint64 contentLength = lengthHeader.isValid() ? lengthHeader.toLongLong() : -1;

    const QString disposition = headerValue(m_reply->rawHeader("Content-Disposition"));
    if (!disposition.isEmpty())
        m_contentDisposition = disposition;
    const QString contentType = headerValue(m_reply->rawHeader("Content-Type"));
    if (!contentType.isEmpty())
        m_contentType = contentType;

    if (status == 206 && m_offset > 0) {
        if (contentLength > 0)
            m_totalBytes = m_offset + contentLength;
        else if (m_request.expectedBytes > 0)
            m_totalBytes = m_request.expectedBytes;
    } else if (status == 200) {
        if (m_offset > 0) {
            // The server ignored the Range request: restart from zero.
            m_file.resize(0);
            m_file.seek(0);
            m_offset = 0;
            m_receivedBytes = 0;
            m_lastSampleBytes = 0;
        }
        if (contentLength > 0)
            m_totalBytes = contentLength;
        else if (m_request.expectedBytes > 0)
            m_totalBytes = m_request.expectedBytes;
    } else if (contentLength > 0) {
        m_totalBytes = m_offset + contentLength;
    }

    if (m_totalBytes > 0)
        emit progress(m_receivedBytes, m_totalBytes, m_speed);
    emit stageChanged(QStringLiteral("Downloading…"));
}

void HttpDownloadEngine::handleReadyRead()
{
    if (!m_reply || m_done)
        return;

    const QByteArray data = m_reply->readAll();
    if (data.isEmpty())
        return;

    const qint64 written = m_file.write(data);
    if (written != data.size()) {
        m_reply->abort();
        m_done = true;
        fail(QStringLiteral("Writing to disk failed. "
                            "Check the available space and permissions."));
        return;
    }
    m_file.flush();
}

void HttpDownloadEngine::handleDownloadProgress(qint64 received, qint64 total)
{
    if (m_done)
        return;

    m_receivedBytes = m_offset + received;
    if (total > 0)
        m_totalBytes = m_offset + total;
    updateSpeed(m_receivedBytes);
    emit progress(m_receivedBytes, m_totalBytes, m_speed);
}

void HttpDownloadEngine::updateSpeed(qint64 absoluteReceived)
{
    if (!m_sampleClock.isValid())
        m_sampleClock.start();
    const qint64 elapsed = m_sampleClock.elapsed();
    if (elapsed >= 300) {
        const qint64 delta = absoluteReceived - m_lastSampleBytes;
        m_speed = delta >= 0
            ? static_cast<double>(delta) * 1000.0 / static_cast<double>(elapsed)
            : 0.0;
        m_lastSampleBytes = absoluteReceived;
        m_sampleClock.restart();
    }
}

void HttpDownloadEngine::handleFinished()
{
    if (m_done)
        return;
    m_done = true;

    QNetworkReply* reply = m_reply;
    m_reply = nullptr;

    m_file.flush();
    m_file.close();

    if (reply)
        reply->deleteLater();

    if (m_cancelRequested) {
        QFile::remove(m_partPath);
        QDir(m_request.tempDirectory).removeRecursively();
        emit canceled();
        return;
    }

    if (m_pauseRequested) {
        emit paused();
        return;
    }

    if (!reply) {
        fail(QStringLiteral("The network connection was interrupted."));
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        fail(ErrorUtils::friendlyNetworkError(reply));
        return;
    }

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200 && status != 206) {
        fail(QStringLiteral("The server returned an unexpected response (HTTP %1).").arg(status));
        return;
    }

    const qint64 fileSize = QFileInfo(m_partPath).size();
    if (m_totalBytes > 0 && fileSize < m_totalBytes) {
        fail(QStringLiteral(
            "The connection was interrupted before the file was complete. "
            "You can resume the download."));
        return;
    }
    if (fileSize <= 0) {
        fail(QStringLiteral("The server did not send any content."));
        return;
    }

    m_finalPath = UrlValidator::uniqueFilePath(m_request.targetDirectory, resolveFileName());

    bool moved = QFile::rename(m_partPath, m_finalPath);
    if (!moved) {
        if (QFile::copy(m_partPath, m_finalPath)) {
            QFile::remove(m_partPath);
            moved = true;
        }
    }

    if (!moved) {
        fail(QStringLiteral(
            "The file was downloaded but could not be moved to the destination folder. "
            "Check the permissions."));
        return;
    }

    QDir(m_request.tempDirectory).removeRecursively();
    Logging::info(QStringLiteral("Direct download completed: %1").arg(m_finalPath));
    emit finished(m_finalPath);
}

QString HttpDownloadEngine::resolveFileName() const
{
    QString name = m_request.directFileName.trimmed();
    if (name.isEmpty())
        name = decodeContentDisposition(m_contentDisposition);
    if (name.isEmpty())
        name = UrlValidator::fileNameFromUrl(m_request.url);

    name = UrlValidator::sanitizeFileName(name);

    const QFileInfo info(name);
    if (info.suffix().isEmpty()) {
        const QString extension = extensionForContentType(m_contentType);
        if (!extension.isEmpty())
            name += QLatin1Char('.') + extension;
    }

    if (name.trimmed().isEmpty())
        name = QStringLiteral("download");
    return name;
}

QString HttpDownloadEngine::extensionForContentType(const QString& contentType) const
{
    const QString type = contentType.section(QLatin1Char(';'), 0, 0).trimmed().toLower();
    if (type == QLatin1String("video/mp4")) return QStringLiteral("mp4");
    if (type == QLatin1String("video/webm")) return QStringLiteral("webm");
    if (type == QLatin1String("video/quicktime")) return QStringLiteral("mov");
    if (type == QLatin1String("video/x-matroska")) return QStringLiteral("mkv");
    if (type == QLatin1String("audio/mpeg")) return QStringLiteral("mp3");
    if (type == QLatin1String("audio/mp4") || type == QLatin1String("audio/x-m4a"))
        return QStringLiteral("m4a");
    if (type == QLatin1String("audio/ogg")) return QStringLiteral("ogg");
    if (type == QLatin1String("audio/wav") || type == QLatin1String("audio/x-wav"))
        return QStringLiteral("wav");
    if (type == QLatin1String("audio/flac")) return QStringLiteral("flac");
    if (type == QLatin1String("audio/aac")) return QStringLiteral("aac");
    return {};
}

void HttpDownloadEngine::pause()
{
    if (m_done)
        return;
    m_pauseRequested = true;
    emit stageChanged(QStringLiteral("Pausing…"));
    if (m_reply) {
        m_reply->abort();
    } else {
        m_done = true;
        if (m_file.isOpen()) {
            m_file.flush();
            m_file.close();
        }
        emit paused();
    }
}

void HttpDownloadEngine::cancel()
{
    if (m_done)
        return;
    m_cancelRequested = true;
    emit stageChanged(QStringLiteral("Canceling…"));
    if (m_reply) {
        m_reply->abort();
    } else {
        m_done = true;
        if (m_file.isOpen()) {
            m_file.flush();
            m_file.close();
        }
        QFile::remove(m_partPath);
        QDir(m_request.tempDirectory).removeRecursively();
        emit canceled();
    }
}

void HttpDownloadEngine::abortImmediately()
{
    if (m_done)
        return;
    m_done = true;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    if (m_file.isOpen()) {
        m_file.flush();
        m_file.close();
    }
}

void HttpDownloadEngine::fail(const QString& message)
{
    Logging::warning(QStringLiteral("Direct download failed: %1").arg(message));
    emit failed(message);
}

} // namespace ytd
