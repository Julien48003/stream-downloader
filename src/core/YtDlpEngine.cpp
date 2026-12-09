#include "ytdownloader/core/YtDlpEngine.h"

#include "ytdownloader/core/ErrorUtils.h"
#include "ytdownloader/core/Formatting.h"
#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/ToolResolver.h"
#include "ytdownloader/core/UrlValidator.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QTimer>

namespace ytd {
namespace {

double numberOrNegative(const QString& text)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    return ok ? value : -1.0;
}

QString progressMarker()
{
    return QStringLiteral("@@YTD_PROGRESS@@");
}

QString fileMarker()
{
    return QStringLiteral("@@YTD_FILE@@");
}

} // namespace

YtDlpEngine::YtDlpEngine(DownloadRequest request, QObject* parent)
    : DownloadEngine(parent)
    , m_request(std::move(request))
    , m_process(new QProcess(this))
{
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::started, this, [this] {
        if (m_done)
            return;
        m_started = true;
        emit started();
        emit stageChanged(QStringLiteral("Downloading…"));
    });

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        m_stdoutBuffer.append(m_process->readAllStandardOutput());
        int newline = m_stdoutBuffer.indexOf('\n');
        while (newline >= 0) {
            const QByteArray raw = m_stdoutBuffer.left(newline);
            m_stdoutBuffer.remove(0, newline + 1);
            QString line = QString::fromUtf8(raw).trimmed();
            line.remove(QLatin1Char('\r'));
            if (!line.isEmpty())
                handleLine(line);
            newline = m_stdoutBuffer.indexOf('\n');
        }
        if (m_stdoutBuffer.size() > 512 * 1024)
            m_stdoutBuffer = m_stdoutBuffer.right(64 * 1024);
    });

    connect(m_process, &QProcess::readyReadStandardError, this, [this] {
        m_stderrBuffer.append(m_process->readAllStandardError());
        int newline = m_stderrBuffer.indexOf('\n');
        while (newline >= 0) {
            const QByteArray raw = m_stderrBuffer.left(newline);
            m_stderrBuffer.remove(0, newline + 1);
            QString line = QString::fromUtf8(raw).trimmed();
            line.remove(QLatin1Char('\r'));
            if (!line.isEmpty()) {
                m_logTail.append(line);
                while (m_logTail.size() > 60)
                    m_logTail.removeFirst();

                if (line.contains(QLatin1String("[Merger]"))
                    || line.contains(QLatin1String("[ExtractAudio]"))
                    || line.contains(QLatin1String("[VideoConvertor]"))) {
                    m_finalizing = true;
                    emit stageChanged(QStringLiteral("Finalizing file…"));
                }
            }
            newline = m_stderrBuffer.indexOf('\n');
        }
        if (m_stderrBuffer.size() > 256 * 1024)
            m_stderrBuffer = m_stderrBuffer.right(64 * 1024);
    });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus status) {
                processFinished(exitCode, static_cast<int>(status));
            });

    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (m_done)
            return;
        if (error == QProcess::FailedToStart) {
            m_done = true;
            emitFailure(QStringLiteral(
                "The yt-dlp component could not be started. "
                "Check that it is present in the application folder."));
        }
    });
}

YtDlpEngine::~YtDlpEngine()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void YtDlpEngine::start()
{
    if (m_done)
        return;

    const QString executable = ToolResolver::findYtDlp();
    if (executable.isEmpty()) {
        m_done = true;
        emitFailure(QStringLiteral(
            "The yt-dlp component could not be found. "
            "Reinstall the application or run scripts\\fetch-tools.ps1."));
        return;
    }

    if (m_request.requiresFfmpeg && ToolResolver::findFfmpeg().isEmpty()) {
        m_done = true;
        emitFailure(QStringLiteral(
            "The ffmpeg component could not be found. This format needs it to "
            "merge the video and audio. See Tools > Check Components."));
        return;
    }

    if (!UrlValidator::ensureWritableDirectory(m_request.targetDirectory)) {
        m_done = true;
        emitFailure(QStringLiteral(
            "The destination folder is missing or read-only: %1")
                        .arg(m_request.targetDirectory));
        return;
    }

    if (!UrlValidator::ensureWritableDirectory(m_request.tempDirectory)) {
        m_done = true;
        emitFailure(QStringLiteral(
            "The working folder could not be created: %1").arg(m_request.tempDirectory));
        return;
    }

    m_arguments = {
        QStringLiteral("--ignore-config"),
        QStringLiteral("--newline"),
        QStringLiteral("--no-playlist"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--no-mtime"),
        QStringLiteral("--continue"),
        QStringLiteral("--no-overwrites"),
        QStringLiteral("--windows-filenames"),
        QStringLiteral("--trim-filenames"), QStringLiteral("170"),
        QStringLiteral("--retries"), QStringLiteral("10"),
        QStringLiteral("--fragment-retries"), QStringLiteral("10"),
        QStringLiteral("--socket-timeout"), QStringLiteral("30"),
        QStringLiteral("--encoding"), QStringLiteral("utf-8"),
        QStringLiteral("--progress"),
        QStringLiteral("--progress-template"),
        QStringLiteral("download:@@YTD_PROGRESS@@%(progress.downloaded_bytes)s|"
                       "%(progress.total_bytes)s|%(progress.total_bytes_estimate)s|"
                       "%(progress.speed)s|%(progress.eta)s"),
        QStringLiteral("--print"),
        QStringLiteral("after_move:@@YTD_FILE@@%(filepath)s"),
        QStringLiteral("--no-simulate"),
        QStringLiteral("--paths"),
        QStringLiteral("home:%1").arg(QDir::toNativeSeparators(m_request.targetDirectory)),
        QStringLiteral("--paths"),
        QStringLiteral("temp:%1").arg(QDir::toNativeSeparators(m_request.tempDirectory)),
        QStringLiteral("--output"),
        QStringLiteral("%(title)s [%(id)s].%(ext)s")
    };

    const QString ffmpeg = ToolResolver::findFfmpeg();
    if (!ffmpeg.isEmpty()) {
        m_arguments << QStringLiteral("--ffmpeg-location")
                    << QDir::toNativeSeparators(ffmpeg);
    }

    if (m_request.audioOnly && m_request.convertAudio) {
        m_arguments << QStringLiteral("--extract-audio")
                    << QStringLiteral("--audio-format")
                    << (m_request.audioFormat.isEmpty() ? QStringLiteral("m4a")
                                                        : m_request.audioFormat)
                    << QStringLiteral("--audio-quality") << QStringLiteral("0");
    }

    if (!m_request.selector.isEmpty())
        m_arguments << QStringLiteral("-f") << m_request.selector;

    m_arguments << QStringLiteral("--") << m_request.url;

    m_clock.start();
    m_sampleClock.start();
    m_lastSampleBytes = 0;

    Logging::info(QStringLiteral("Starting yt-dlp for \"%1\" (%2)")
                      .arg(m_request.title, m_request.selector));
    m_process->setWorkingDirectory(m_request.targetDirectory);
    m_process->start(executable, m_arguments);
}

void YtDlpEngine::handleLine(const QString& line)
{
    if (line.startsWith(progressMarker())) {
        handleProgress(line.mid(progressMarker().size()));
        return;
    }

    if (line.startsWith(fileMarker())) {
        m_finalPath = line.mid(fileMarker().size()).trimmed();
        return;
    }

    static const QRegularExpression already(
        QStringLiteral("^\\[download\\] (.+) has already been downloaded"));
    static const QRegularExpression destination(
        QStringLiteral("^\\[download\\] Destination: (.+)$"));

    const QRegularExpressionMatch alreadyMatch = already.match(line);
    if (alreadyMatch.hasMatch())
        m_alreadyDownloadedPath = alreadyMatch.captured(1).trimmed();

    const QRegularExpressionMatch destinationMatch = destination.match(line);
    if (destinationMatch.hasMatch())
        m_destinationPath = destinationMatch.captured(1).trimmed();

    if (line.contains(QLatin1String("[Merger]"))
        || line.contains(QLatin1String("[ExtractAudio]"))
        || line.contains(QLatin1String("[VideoConvertor]"))) {
        if (!m_finalizing) {
            m_finalizing = true;
            emit stageChanged(QStringLiteral("Finalizing file…"));
        }
    }
}

void YtDlpEngine::handleProgress(const QString& payload)
{
    const QStringList parts = payload.split(QLatin1Char('|'));
    if (parts.size() < 4)
        return;

    const double downloadedNumber = numberOrNegative(parts.value(0));
    double totalNumber = numberOrNegative(parts.value(1));
    if (totalNumber <= 0.0)
        totalNumber = numberOrNegative(parts.value(2));
    double speedNumber = numberOrNegative(parts.value(3));

    const qint64 downloaded = downloadedNumber >= 0.0
        ? static_cast<qint64>(downloadedNumber) : 0;
    const qint64 total = totalNumber > 0.0
        ? static_cast<qint64>(totalNumber) : -1;

    if (speedNumber < 0.0 && m_sampleClock.isValid()) {
        const qint64 elapsed = m_sampleClock.elapsed();
        if (elapsed >= 300) {
            const qint64 delta = downloaded - m_lastSampleBytes;
            speedNumber = delta >= 0
                ? static_cast<double>(delta) * 1000.0 / static_cast<double>(elapsed)
                : 0.0;
            m_sampleClock.restart();
            m_lastSampleBytes = downloaded;
        } else {
            speedNumber = m_lastSpeed;
        }
    }
    if (speedNumber >= 0.0)
        m_lastSpeed = speedNumber;

    if (!m_started) {
        m_started = true;
        emit started();
    }

    emit progress(downloaded, total, qMax(0.0, speedNumber));
}

void YtDlpEngine::processFinished(int exitCode, int exitStatus)
{
    if (m_done)
        return;
    m_done = true;

    if (m_pauseRequested) {
        Logging::info(QStringLiteral("Task paused: %1").arg(m_request.title));
        emit paused();
        return;
    }

    if (m_cancelRequested) {
        Logging::info(QStringLiteral("Task canceled: %1").arg(m_request.title));
        QDir(m_request.tempDirectory).removeRecursively();
        emit canceled();
        return;
    }

    if (exitStatus != static_cast<int>(QProcess::NormalExit) || exitCode != 0) {
        QString errorText = QString::fromUtf8(m_stderrBuffer);
        if (errorText.trimmed().isEmpty() && !m_logTail.isEmpty())
            errorText = m_logTail.join(QLatin1Char('\n'));
        emitFailure(ErrorUtils::friendlyYtDlpError(errorText));
        return;
    }

    QString finalPath = m_finalPath.trimmed();
    if (finalPath.isEmpty())
        finalPath = m_alreadyDownloadedPath.trimmed();
    if (finalPath.isEmpty())
        finalPath = m_destinationPath.trimmed();

    QFileInfo info(finalPath);
    if (finalPath.isEmpty() || !info.exists() || !info.isFile()) {
        emitFailure(QStringLiteral(
            "The download finished, but the final file could not be located. "
            "Check the destination folder."));
        return;
    }

    QDir(m_request.tempDirectory).removeRecursively();
    Logging::info(QStringLiteral("Download completed: %1").arg(finalPath));
    emit finished(info.absoluteFilePath());
}

void YtDlpEngine::pause()
{
    if (m_done)
        return;
    m_pauseRequested = true;
    emit stageChanged(QStringLiteral("Pausing…"));

    if (m_process->state() == QProcess::NotRunning) {
        m_done = true;
        emit paused();
        return;
    }

    m_process->terminate();
    killAfterDelay();
}

void YtDlpEngine::cancel()
{
    if (m_done)
        return;
    m_cancelRequested = true;
    emit stageChanged(QStringLiteral("Canceling…"));

    if (m_process->state() == QProcess::NotRunning) {
        m_done = true;
        QDir(m_request.tempDirectory).removeRecursively();
        emit canceled();
        return;
    }

    m_process->terminate();
    killAfterDelay();
}

void YtDlpEngine::abortImmediately()
{
    if (m_done)
        return;
    m_done = true;
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void YtDlpEngine::killAfterDelay()
{
    QTimer::singleShot(2500, this, [this] {
        if (!m_done && m_process && m_process->state() != QProcess::NotRunning) {
            Logging::warning(QStringLiteral("Forcing yt-dlp to stop."));
            m_process->kill();
        }
    });
}

void YtDlpEngine::emitFailure(const QString& message)
{
    Logging::warning(QStringLiteral("Download failed: %1").arg(message));
    emit failed(message);
}

QString YtDlpEngine::buildArguments() const
{
    return m_arguments.join(QLatin1Char(' '));
}

} // namespace ytd
