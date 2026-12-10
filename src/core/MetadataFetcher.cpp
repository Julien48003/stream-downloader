#include "ytdownloader/core/MetadataFetcher.h"

#include "ytdownloader/core/ErrorUtils.h"
#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/ToolResolver.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QTimer>

#include <algorithm>

namespace ytd {
namespace {

struct RawFormat {
    QString id;
    QString ext;
    QString vcodec;
    QString acodec;
    QString protocol;
    QString note;
    int height = 0;
    double fps = 0.0;
    double tbr = 0.0;
    double abr = 0.0;
    qint64 bytes = -1;
    bool hasVideo = false;
    bool hasAudio = false;
    bool fragmented = false;
};

qint64 rawBytes(const QJsonObject& object)
{
    const double exact = object.value(QStringLiteral("filesize")).toDouble(-1.0);
    if (exact > 0)
        return static_cast<qint64>(exact);
    const double approximate = object.value(QStringLiteral("filesize_approx")).toDouble(-1.0);
    if (approximate > 0)
        return static_cast<qint64>(approximate);
    return -1;
}

qint64 estimatedBytes(double tbrKbps, double durationSeconds)
{
    if (tbrKbps <= 0.0 || durationSeconds <= 0.0)
        return -1;
    return static_cast<qint64>(tbrKbps * 1000.0 / 8.0 * durationSeconds);
}

QString qualityLabel(const RawFormat& video)
{
    if (video.height >= 4320)
        return QStringLiteral("8K (%1p)").arg(video.height);
    if (video.height >= 2160)
        return QStringLiteral("4K (%1p)").arg(video.height);
    if (video.height >= 1440)
        return QStringLiteral("1440p (2K)");
    if (video.height >= 1080)
        return QStringLiteral("1080p (Full HD)");
    if (video.height >= 720)
        return QStringLiteral("720p (HD)");
    return QStringLiteral("%1p").arg(video.height);
}

int scoreVideo(const RawFormat& format)
{
    int score = 0;
    if (format.protocol == QLatin1String("https") || format.protocol == QLatin1String("http"))
        score += 60;
    else if (format.fragmented)
        score += 5;
    if (format.ext == QLatin1String("mp4"))
        score += 30;
    if (format.bytes > 0)
        score += 20;
    score += qMin(20, static_cast<int>(format.tbr / 200.0));
    score += qMin(10, static_cast<int>(format.fps));
    return score;
}

int scoreAudio(const RawFormat& format)
{
    int score = 0;
    if (format.ext == QLatin1String("m4a"))
        score += 50;
    if (format.protocol == QLatin1String("https") || format.protocol == QLatin1String("http"))
        score += 40;
    if (format.bytes > 0)
        score += 20;
    score += qMin(30, static_cast<int>(format.abr / 10.0));
    return score;
}

QString displayPlatform(const QString& extractor)
{
    const QString lower = extractor.toLower();
    if (lower.startsWith(QLatin1String("twitch")))
        return QStringLiteral("Twitch");
    if (lower.startsWith(QLatin1String("kick")))
        return QStringLiteral("Kick");
    if (lower.startsWith(QLatin1String("youtube")) || lower == QLatin1String("youtube"))
        return QStringLiteral("YouTube");
    return extractor;
}

} // namespace

bool MediaInfoParser::parse(const QByteArray& json, MediaInfo* info, QString* errorMessage)
{
    if (!info) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Internal error.");
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("The analysis service response is unreadable.");
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("_type")).toString() == QLatin1String("playlist")
        || (root.contains(QStringLiteral("entries")) && !root.contains(QStringLiteral("formats")))) {
        if (errorMessage)
            *errorMessage = QStringLiteral(
                "Playlists are not supported. "
                "Use the address of a single video.");
        return false;
    }

    MediaInfo result;
    result.url = root.value(QStringLiteral("webpage_url")).toString();
    result.title = root.value(QStringLiteral("title")).toString().trimmed();
    result.uploader = root.value(QStringLiteral("uploader")).toString();
    if (result.uploader.isEmpty())
        result.uploader = root.value(QStringLiteral("channel")).toString();
    result.platform = displayPlatform(root.value(QStringLiteral("extractor_key")).toString());
    result.thumbnailUrl = root.value(QStringLiteral("thumbnail")).toString();
    result.durationSeconds = root.value(QStringLiteral("duration")).toDouble(0.0);
    result.isLive = root.value(QStringLiteral("is_live")).toBool(false);

    if (result.title.isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("The content title could not be determined.");
        return false;
    }

    const QJsonArray formats = root.value(QStringLiteral("formats")).toArray();
    if (formats.isEmpty() && !result.isLive) {
        if (errorMessage)
            *errorMessage = QStringLiteral("No downloadable format was found.");
        return false;
    }

    // Validate that at least one usable video or audio stream is present.
    bool foundUsable = false;
    for (const QJsonValue& value : formats) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();
        const QString vcodec = object.value(QStringLiteral("vcodec")).toString(QStringLiteral("none"));
        const QString acodec = object.value(QStringLiteral("acodec")).toString(QStringLiteral("none"));
        const QString ext = object.value(QStringLiteral("ext")).toString();
        if (ext == QLatin1String("mhtml"))
            continue;
        if (vcodec != QLatin1String("none") || acodec != QLatin1String("none")) {
            foundUsable = true;
            break;
        }
    }

    if (!foundUsable && !result.isLive) {
        if (errorMessage)
            *errorMessage = QStringLiteral("No downloadable media was found at this address.");
        return false;
    }

    *info = result;
    return true;
}

QList<MediaFormat> MediaInfoParser::buildFormatChoices(const MediaInfo& info,
                                                      const QByteArray& json,
                                                      double durationSeconds)
{
    QList<MediaFormat> choices;

    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject())
        return choices;
    const QJsonArray formats = document.object().value(QStringLiteral("formats")).toArray();

    QList<RawFormat> videos;
    QList<RawFormat> audios;
    for (const QJsonValue& value : formats) {
        if (!value.isObject())
            continue;
        const QJsonObject object = value.toObject();

        RawFormat format;
        format.id = object.value(QStringLiteral("format_id")).toString();
        format.ext = object.value(QStringLiteral("ext")).toString();
        format.vcodec = object.value(QStringLiteral("vcodec")).toString(QStringLiteral("none"));
        format.acodec = object.value(QStringLiteral("acodec")).toString(QStringLiteral("none"));
        format.protocol = object.value(QStringLiteral("protocol")).toString();
        format.note = object.value(QStringLiteral("format_note")).toString();
        format.height = object.value(QStringLiteral("height")).toInt(0);
        format.fps = object.value(QStringLiteral("fps")).toDouble(0.0);
        format.tbr = object.value(QStringLiteral("tbr")).toDouble(0.0);
        format.abr = object.value(QStringLiteral("abr")).toDouble(0.0);
        format.bytes = rawBytes(object);
        format.hasVideo = format.vcodec != QLatin1String("none");
        format.hasAudio = format.acodec != QLatin1String("none");
        format.fragmented = format.protocol.contains(QLatin1String("m3u8"))
            || format.protocol.contains(QLatin1String("dash"));

        if (format.id.isEmpty() || format.ext.isEmpty() || format.ext == QLatin1String("mhtml"))
            continue;
        if (!format.hasVideo && !format.hasAudio)
            continue;

        if (format.hasVideo && format.height > 0)
            videos.append(format);
        if (format.hasAudio && !format.hasVideo)
            audios.append(format);
    }

    std::sort(videos.begin(), videos.end(), [](const RawFormat& lhs, const RawFormat& rhs) {
        if (lhs.height != rhs.height)
            return lhs.height > rhs.height;
        return scoreVideo(lhs) > scoreVideo(rhs);
    });
    std::sort(audios.begin(), audios.end(), [](const RawFormat& lhs, const RawFormat& rhs) {
        return scoreAudio(lhs) > scoreAudio(rhs);
    });

    const RawFormat* bestAudio = audios.isEmpty() ? nullptr : &audios.first();

    // Live streams and other sources can expose a single generic format.
    {
        MediaFormat best;
        best.extension = info.isLive ? QStringLiteral("LIVE") : QStringLiteral("Auto");
        best.quality = info.isLive ? QStringLiteral("Live stream (best available)")
                                   : QStringLiteral("Best available");
        best.selector = info.isLive
            ? QStringLiteral("best/bestvideo*+bestaudio/best")
            : QStringLiteral("bestvideo*[ext=mp4]+bestaudio[ext=m4a]/bestvideo*+bestaudio/best");
        best.requiresFfmpeg = !info.isLive;
        best.note = info.isLive
            ? QStringLiteral("Records the live stream until it ends or the task is canceled. "
                             "Pausing is unavailable.")
            : QStringLiteral("Automatically selects the best available video and audio streams.");
        choices.append(best);
    }

    QSet<int> seenHeights;
    for (const RawFormat& video : videos) {
        if (seenHeights.contains(video.height))
            continue;
        seenHeights.insert(video.height);
        if (seenHeights.size() > 8)
            break;

        MediaFormat choice;
        choice.extension = video.ext.toUpper();
        choice.quality = qualityLabel(video);
        choice.approxBytes = video.bytes;
        if (choice.approxBytes <= 0)
            choice.approxBytes = estimatedBytes(video.tbr, durationSeconds);

        const bool progressive = video.hasAudio;
        if (progressive) {
            choice.selector = video.id;
            choice.note = info.isLive
                ? QStringLiteral("Live stream quality; recording continues until the stream ends.")
                : QStringLiteral("Video file with audio; no merging required.");
        } else if (bestAudio) {
            choice.selector = QStringLiteral("%1+%2/%1+bestaudio/best")
                                  .arg(video.id, bestAudio->id);
            choice.requiresFfmpeg = true;
            choice.note = info.isLive
                ? QStringLiteral("Live stream quality; video and audio are merged with ffmpeg.")
                : QStringLiteral("Video and audio are merged with ffmpeg.");
            if (video.bytes > 0 && bestAudio->bytes > 0)
                choice.approxBytes = video.bytes + bestAudio->bytes;
            else if (video.bytes <= 0 && bestAudio->bytes > 0)
                choice.approxBytes = bestAudio->bytes;
        } else {
            choice.selector = QStringLiteral("%1+bestaudio/best").arg(video.id);
            choice.requiresFfmpeg = true;
            choice.note = QStringLiteral("Video and audio are merged with ffmpeg.");
        }
        choices.append(choice);
    }

    // Audio extraction is offered for finished videos, not for live recordings.
    if (bestAudio && !info.isLive) {
        MediaFormat audio;
        audio.extension = QStringLiteral("M4A");
        audio.quality = QStringLiteral("Best audio quality");
        audio.selector = QStringLiteral("bestaudio[ext=m4a]/bestaudio");
        audio.audioOnly = true;
        audio.convertAudio = true;
        audio.audioFormat = QStringLiteral("m4a");
        audio.requiresFfmpeg = true;
        audio.approxBytes = bestAudio->bytes;
        if (audio.approxBytes <= 0)
            audio.approxBytes = estimatedBytes(bestAudio->abr, durationSeconds);
        audio.note = QStringLiteral("Audio track converted to M4A with ffmpeg.");
        choices.append(audio);

        MediaFormat mp3;
        mp3.extension = QStringLiteral("MP3");
        mp3.quality = QStringLiteral("192 kb/s");
        mp3.selector = QStringLiteral("bestaudio/best");
        mp3.audioOnly = true;
        mp3.convertAudio = true;
        mp3.audioFormat = QStringLiteral("mp3");
        mp3.requiresFfmpeg = true;
        mp3.note = QStringLiteral("Audio track converted to 192 kb/s MP3 with ffmpeg.");
        choices.append(mp3);
    }

    return choices;
}

MetadataFetcher::MetadataFetcher(QObject* parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    , m_timeout(new QTimer(this))
{
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        m_standardOutput.append(m_process->readAllStandardOutput());
        if (m_standardOutput.size() > 8 * 1024 * 1024)
            m_standardOutput = m_standardOutput.right(8 * 1024 * 1024);
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        m_standardError.append(m_process->readAllStandardError());
        if (m_standardError.size() > 256 * 1024)
            m_standardError = m_standardError.right(256 * 1024);
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus status) {
                handleProcessFinished(exitCode, static_cast<int>(status));
            });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        handleProcessError(static_cast<int>(error));
    });

    m_timeout->setSingleShot(true);
    m_timeout->setInterval(90000);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        if (m_done)
            return;
        stopProcess();
        finishWithError(QStringLiteral(
            "The analysis timed out. Check your Internet connection."));
    });
}

MetadataFetcher::~MetadataFetcher()
{
    cancel();
}

void MetadataFetcher::fetch(const QString& url)
{
    cancel();
    m_done = false;
    m_canceled = false;
    m_standardOutput.clear();
    m_standardError.clear();
    m_url = url;

    const QString executable = ToolResolver::findYtDlp();
    if (executable.isEmpty()) {
        QTimer::singleShot(0, this, [this] {
            finishWithError(QStringLiteral(
                "The yt-dlp component could not be found. "
                "Reinstall the application or run scripts\\fetch-tools.ps1."));
        });
        return;
    }

    QStringList arguments = {
        QStringLiteral("--ignore-config"),
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--no-progress"),
        QStringLiteral("--socket-timeout"), QStringLiteral("25"),
        QStringLiteral("--retries"), QStringLiteral("3"),
        QStringLiteral("--encoding"), QStringLiteral("utf-8"),
        QStringLiteral("-J"),
        QStringLiteral("--"),
        url
    };

    Logging::info(QStringLiteral("Fetching metadata: %1").arg(url));
    m_process->setWorkingDirectory(ToolResolver::applicationDirectory());
    m_process->start(executable, arguments);
    m_timeout->start();
}

void MetadataFetcher::cancel()
{
    m_canceled = true;
    m_done = true;
    if (m_timeout)
        m_timeout->stop();
    stopProcess();
}

void MetadataFetcher::stopProcess()
{
    if (!m_process)
        return;
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void MetadataFetcher::handleProcessFinished(int exitCode, int exitStatus)
{
    if (m_done)
        return;
    m_done = true;
    m_timeout->stop();

    if (exitStatus != static_cast<int>(QProcess::NormalExit) || exitCode != 0) {
        finishWithError(ErrorUtils::friendlyYtDlpError(
            QString::fromUtf8(m_standardError)));
        return;
    }

    QByteArray payload = m_standardOutput.trimmed();
    const int firstBrace = payload.indexOf('{');
    const int lastBrace = payload.lastIndexOf('}');
    if (firstBrace >= 0 && lastBrace > firstBrace)
        payload = payload.mid(firstBrace, lastBrace - firstBrace + 1);

    MediaInfo info;
    QString error;
    if (!MediaInfoParser::parse(payload, &info, &error)) {
        finishWithError(error);
        return;
    }

    info.url = m_url;
    info.formats = MediaInfoParser::buildFormatChoices(
        info, payload, info.durationSeconds);
    if (info.formats.isEmpty()) {
        finishWithError(QStringLiteral(
            "No downloadable format was found for this content."));
        return;
    }

    emit finished(info);
}

void MetadataFetcher::handleProcessError(int error)
{
    if (m_done)
        return;
    if (error == QProcess::FailedToStart) {
        m_done = true;
        m_timeout->stop();
        finishWithError(QStringLiteral(
            "The yt-dlp component could not be started. "
            "Check that it is present in the application folder."));
    }
}

void MetadataFetcher::finishWithError(const QString& message)
{
    if (m_canceled)
        return;
    m_done = true;
    if (m_timeout)
        m_timeout->stop();
    emit failed(message);
}

} // namespace ytd
