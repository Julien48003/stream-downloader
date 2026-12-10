#include "ytdownloader/core/DownloadTask.h"

#include "ytdownloader/core/Formatting.h"

#include <QFileInfo>

namespace ytd {

DownloadTask::DownloadTask()
    : id(QUuid::createUuid())
    , createdAt(QDateTime::currentDateTime())
{
}

bool DownloadTask::canStart() const
{
    return state == TaskState::Queued
        || state == TaskState::Paused
        || state == TaskState::Failed
        || state == TaskState::Canceled;
}

bool DownloadTask::canPause() const
{
    if (isLive)
        return false;
    return state == TaskState::Downloading
        || state == TaskState::Preparing;
}

bool DownloadTask::canCancel() const
{
    return isActive()
        || state == TaskState::Queued
        || state == TaskState::Paused;
}

int DownloadTask::progressPercent() const
{
    if (state == TaskState::Completed)
        return 100;
    if (totalBytes > 0) {
        const double ratio = static_cast<double>(downloadedBytes) / static_cast<double>(totalBytes);
        return qBound(0, static_cast<int>(ratio * 100.0), 100);
    }
    return -1;
}

QString DownloadTask::displayName() const
{
    if (!title.trimmed().isEmpty())
        return title.trimmed();
    if (!url.trimmed().isEmpty())
        return url;
    return QStringLiteral("Untitled task");
}

QString DownloadTask::displayFormat() const
{
    return extension.isEmpty() ? QStringLiteral("—") : extension.toUpper();
}

QString DownloadTask::displaySize() const
{
    return totalBytes > 0 ? Formatting::bytes(totalBytes) : QStringLiteral("—");
}

QString DownloadTask::displayProgress() const
{
    if (state == TaskState::Completed)
        return QStringLiteral("100 %");
    if (totalBytes <= 0)
        return (state == TaskState::Downloading) ? QStringLiteral("…") : QStringLiteral("—");
    return Formatting::percent(downloadedBytes, totalBytes);
}

QString DownloadTask::displayStateText() const
{
    if (isLive && (state == TaskState::Downloading || state == TaskState::Preparing))
        return QStringLiteral("Recording");
    return taskStateText(state);
}

QJsonObject DownloadTask::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), id.toString(QUuid::WithoutBraces));
    object.insert(QStringLiteral("url"), url);
    object.insert(QStringLiteral("title"), title);
    object.insert(QStringLiteral("selector"), selector);
    object.insert(QStringLiteral("extension"), extension);
    object.insert(QStringLiteral("quality"), quality);
    object.insert(QStringLiteral("kind"), kind == TaskKind::DirectHttp
                  ? QStringLiteral("direct") : QStringLiteral("ytdlp"));
    object.insert(QStringLiteral("state"), taskStateKey(state));
    object.insert(QStringLiteral("totalBytes"), static_cast<double>(totalBytes));
    object.insert(QStringLiteral("downloadedBytes"), static_cast<double>(downloadedBytes));
    object.insert(QStringLiteral("targetDirectory"), targetDirectory);
    object.insert(QStringLiteral("tempDirectory"), tempDirectory);
    object.insert(QStringLiteral("filePath"), filePath);
    object.insert(QStringLiteral("errorMessage"), errorMessage);
    object.insert(QStringLiteral("directFileName"), directFileName);
    object.insert(QStringLiteral("audioOnly"), audioOnly);
    object.insert(QStringLiteral("convertAudio"), convertAudio);
    object.insert(QStringLiteral("requiresFfmpeg"), requiresFfmpeg);
    object.insert(QStringLiteral("isLive"), isLive);
    object.insert(QStringLiteral("audioFormat"), audioFormat);
    object.insert(QStringLiteral("createdAt"), createdAt.toString(Qt::ISODate));
    object.insert(QStringLiteral("completedAt"), completedAt.toString(Qt::ISODate));
    return object;
}

std::unique_ptr<DownloadTask> DownloadTask::fromJson(const QJsonObject& object)
{
    const QUuid id(object.value(QStringLiteral("id")).toString());
    if (id.isNull())
        return nullptr;

    auto task = std::make_unique<DownloadTask>();
    task->id = id;
    task->url = object.value(QStringLiteral("url")).toString();
    task->title = object.value(QStringLiteral("title")).toString();
    task->selector = object.value(QStringLiteral("selector")).toString();
    task->extension = object.value(QStringLiteral("extension")).toString(QStringLiteral("MP4"));
    task->quality = object.value(QStringLiteral("quality")).toString(QStringLiteral("Original"));
    task->kind = object.value(QStringLiteral("kind")).toString() == QLatin1String("direct")
        ? TaskKind::DirectHttp : TaskKind::YtDlp;
    task->state = taskStateFromKey(object.value(QStringLiteral("state")).toString(),
                                  TaskState::Paused);
    task->totalBytes = static_cast<qint64>(
        object.value(QStringLiteral("totalBytes")).toDouble(-1));
    task->downloadedBytes = static_cast<qint64>(
        object.value(QStringLiteral("downloadedBytes")).toDouble(0));
    task->targetDirectory = object.value(QStringLiteral("targetDirectory")).toString();
    task->tempDirectory = object.value(QStringLiteral("tempDirectory")).toString();
    task->filePath = object.value(QStringLiteral("filePath")).toString();
    task->errorMessage = object.value(QStringLiteral("errorMessage")).toString();
    task->directFileName = object.value(QStringLiteral("directFileName")).toString();
    task->audioOnly = object.value(QStringLiteral("audioOnly")).toBool();
    task->convertAudio = object.value(QStringLiteral("convertAudio")).toBool();
    task->requiresFfmpeg = object.value(QStringLiteral("requiresFfmpeg")).toBool();
    task->isLive = object.value(QStringLiteral("isLive")).toBool();
    task->audioFormat = object.value(QStringLiteral("audioFormat")).toString();
    task->createdAt = QDateTime::fromString(
        object.value(QStringLiteral("createdAt")).toString(), Qt::ISODate);
    task->completedAt = QDateTime::fromString(
        object.value(QStringLiteral("completedAt")).toString(), Qt::ISODate);

    if (!task->createdAt.isValid())
        task->createdAt = QDateTime::currentDateTime();

    return task;
}

DownloadRequest DownloadTask::toRequest() const
{
    DownloadRequest request;
    request.kind = kind;
    request.url = url;
    request.title = title;
    request.selector = selector;
    request.extension = extension;
    request.quality = quality;
    request.targetDirectory = targetDirectory;
    request.tempDirectory = tempDirectory;
    request.directFileName = directFileName;
    request.audioFormat = audioFormat;
    request.audioOnly = audioOnly;
    request.convertAudio = convertAudio;
    request.requiresFfmpeg = requiresFfmpeg;
    request.isLive = isLive;
    request.expectedBytes = totalBytes;
    return request;
}

std::unique_ptr<DownloadTask> DownloadTask::fromRequest(const DownloadRequest& request)
{
    auto task = std::make_unique<DownloadTask>();
    task->url = request.url;
    task->title = request.title;
    task->selector = request.selector;
    task->extension = request.extension;
    task->quality = request.quality;
    task->kind = request.kind;
    task->targetDirectory = request.targetDirectory;
    task->tempDirectory = request.tempDirectory;
    task->directFileName = request.directFileName;
    task->audioOnly = request.audioOnly;
    task->convertAudio = request.convertAudio;
    task->requiresFfmpeg = request.requiresFfmpeg;
    task->isLive = request.isLive;
    task->audioFormat = request.audioFormat;
    task->totalBytes = request.expectedBytes;
    return task;
}

} // namespace ytd
