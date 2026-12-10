#pragma once

#include "ytdownloader/core/Types.h"

#include <QJsonObject>
#include <QString>
#include <QUuid>

#include <memory>

namespace ytd {

/// In-memory description of one queued or finished download.
class DownloadTask {
public:
    DownloadTask();

    QUuid id;
    QString url;
    QString title;
    QString selector;
    QString extension = QStringLiteral("MP4");
    QString quality = QStringLiteral("Original");
    TaskKind kind = TaskKind::YtDlp;
    TaskState state = TaskState::Queued;

    qint64 totalBytes = -1;
    qint64 downloadedBytes = 0;
    double speedBytesPerSecond = 0.0;

    QString targetDirectory;
    QString tempDirectory;
    QString filePath;
    QString errorMessage;
    QString directFileName;

    bool audioOnly = false;
    bool convertAudio = false;
    bool requiresFfmpeg = false;
    bool isLive = false;
    QString audioFormat;

    QDateTime createdAt;
    QDateTime completedAt;

    bool isActive() const { return isActiveState(state); }
    bool canStart() const;
    bool canPause() const;
    bool canCancel() const;

    /// -1 when the total is not known.
    int progressPercent() const;

    QString displayName() const;
    QString displayFormat() const;
    QString displaySize() const;
    QString displayProgress() const;
    QString displayStateText() const;

    QJsonObject toJson() const;
    static std::unique_ptr<DownloadTask> fromJson(const QJsonObject& object);

    DownloadRequest toRequest() const;
    static std::unique_ptr<DownloadTask> fromRequest(const DownloadRequest& request);
};

} // namespace ytd
