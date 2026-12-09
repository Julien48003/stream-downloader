#pragma once

#include "ytdownloader/core/DownloadEngine.h"
#include "ytdownloader/core/Types.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QStringList>

class QProcess;

namespace ytd {

/// Downloads through the bundled yt-dlp executable. Supports pause/resume
/// because yt-dlp keeps its partial files in a task-specific directory.
class YtDlpEngine : public DownloadEngine {
    Q_OBJECT
public:
    explicit YtDlpEngine(DownloadRequest request, QObject* parent = nullptr);
    ~YtDlpEngine() override;

    void start() override;
    void pause() override;
    void cancel() override;
    void abortImmediately() override;

private:
    void handleLine(const QString& line);
    void handleProgress(const QString& payload);
    void processFinished(int exitCode, int exitStatus);
    void emitFailure(const QString& message);
    void killAfterDelay();
    QString buildArguments() const;

    DownloadRequest m_request;
    QProcess* m_process = nullptr;
    QElapsedTimer m_clock;
    QElapsedTimer m_sampleClock;
    QString m_finalPath;
    QString m_alreadyDownloadedPath;
    QString m_destinationPath;
    QStringList m_logTail;
    QByteArray m_stdoutBuffer;
    QByteArray m_stderrBuffer;
    QStringList m_arguments;
    qint64 m_lastSampleBytes = 0;
    double m_lastSpeed = 0.0;
    bool m_done = false;
    bool m_started = false;
    bool m_pauseRequested = false;
    bool m_cancelRequested = false;
    bool m_finalizing = false;
};

} // namespace ytd
