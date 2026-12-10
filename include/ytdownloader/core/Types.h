#pragma once

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>

namespace ytd {

enum class TaskState {
    Queued,
    Preparing,
    Downloading,
    Paused,
    Finalizing,
    Completed,
    Failed,
    Canceled
};

enum class TaskKind {
    YtDlp,
    DirectHttp
};

/// English label shown in the user interface.
QString taskStateText(TaskState state);

/// Stable identifier used in the session and history files.
QString taskStateKey(TaskState state);
TaskState taskStateFromKey(const QString& key, TaskState fallback = TaskState::Queued);

bool isActiveState(TaskState state);
bool isTerminalState(TaskState state);

/// One entry of the format selector offered in the add-task dialog.
struct MediaFormat {
    QString extension;            // "MP4", "M4A", "MP3"
    QString quality;              // "1080p", "Best available", ...
    QString selector;             // yt-dlp -f selector
    QString note;                 // extra explanation, shown as tooltip
    qint64 approxBytes = -1;
    bool audioOnly = false;
    bool convertAudio = false;    // requires --extract-audio
    QString audioFormat;          // "mp3", "m4a" when convertAudio is true
    bool requiresFfmpeg = false;

    bool isValid() const { return !selector.isEmpty() && !extension.isEmpty(); }
};

/// Metadata resolved for a media URL.
struct MediaInfo {
    QString url;
    QString title;
    QString uploader;
    QString platform;
    QString thumbnailUrl;
    double durationSeconds = 0.0;
    bool isPlaylist = false;
    bool isLive = false;
    QList<MediaFormat> formats;
};

/// Everything needed by an engine to start one transfer.
struct DownloadRequest {
    TaskKind kind = TaskKind::YtDlp;
    QString url;
    QString title;
    QString selector;
    QString extension = QStringLiteral("MP4");
    QString quality = QStringLiteral("Original");
    QString targetDirectory;
    QString tempDirectory;
    QString directFileName;
    QString audioFormat;
    bool audioOnly = false;
    bool convertAudio = false;
    bool requiresFfmpeg = false;
    bool isLive = false;
    qint64 expectedBytes = -1;
};

} // namespace ytd

Q_DECLARE_METATYPE(ytd::MediaInfo)
