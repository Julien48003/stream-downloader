#include "ytdownloader/core/DownloadManager.h"

#include "ytdownloader/core/DownloadEngine.h"
#include "ytdownloader/core/HistoryStore.h"
#include "ytdownloader/core/HttpDownloadEngine.h"
#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/UrlValidator.h"
#include "ytdownloader/core/YtDlpEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace ytd {
namespace {

DownloadEngine* createDefaultEngine(const DownloadRequest& request, QObject* parent)
{
    if (request.kind == TaskKind::DirectHttp)
        return new HttpDownloadEngine(request, parent);
    return new YtDlpEngine(request, parent);
}

} // namespace

DownloadManager::DownloadManager(QObject* parent)
    : QObject(parent)
    , m_engineFactory(&createDefaultEngine)
{
}

DownloadManager::~DownloadManager()
{
    for (auto& entry : m_engines) {
        if (DownloadEngine* engine = entry) {
            engine->disconnect(this);
            engine->abortImmediately();
        }
    }
    m_engines.clear();
}

void DownloadManager::setEngineFactory(EngineFactory factory)
{
    m_engineFactory = factory ? std::move(factory) : &createDefaultEngine;
}

void DownloadManager::setHistoryStore(HistoryStore* history)
{
    m_history = history;
}

void DownloadManager::setMaxConcurrent(int maximum)
{
    const int bounded = qBound(1, maximum, 8);
    if (bounded == m_maxConcurrent)
        return;
    m_maxConcurrent = bounded;
    emit statsChanged();
    schedule();
}

DownloadTask* DownloadManager::addTask(const DownloadRequest& request)
{
    if (!UrlValidator::isValidHttpUrl(request.url)) {
        emit message(QStringLiteral("The supplied address is not valid."));
        return nullptr;
    }
    if (request.targetDirectory.trimmed().isEmpty()) {
        emit message(QStringLiteral("No destination folder was specified."));
        return nullptr;
    }

    auto task = DownloadTask::fromRequest(request);
    if (!task)
        return nullptr;

    if (task->title.trimmed().isEmpty())
        task->title = UrlValidator::fileNameFromUrl(task->url);
    if (task->tempDirectory.trimmed().isEmpty())
        task->tempDirectory = defaultTempDirectory(task->id.toString(QUuid::WithoutBraces));
    task->targetDirectory = QDir::cleanPath(task->targetDirectory);
    task->tempDirectory = QDir::cleanPath(task->tempDirectory);
    task->state = TaskState::Queued;
    task->downloadedBytes = 0;
    task->speedBytesPerSecond = 0.0;
    task->errorMessage.clear();

    DownloadTask* raw = task.get();
    m_tasks.push_back(std::move(task));

    Logging::info(QStringLiteral("Task added: \"%1\" (%2)")
                      .arg(raw->title, raw->url));
    emit taskAdded(raw->id);
    emit statsChanged();
    schedule();
    return raw;
}

bool DownloadManager::removeTask(const QUuid& id)
{
    const int index = rowOf(id);
    if (index < 0)
        return false;

    if (DownloadEngine* engine = m_engines.take(id)) {
        engine->disconnect(this);
        engine->abortImmediately();
        engine->deleteLater();
    }

    const QString tempDirectory = m_tasks.at(static_cast<size_t>(index))->tempDirectory;
    if (!tempDirectory.isEmpty())
        QDir(tempDirectory).removeRecursively();

    m_tasks.erase(m_tasks.begin() + index);
    emit taskRemoved(id);
    emit statsChanged();
    schedule();
    return true;
}

DownloadTask* DownloadManager::task(const QUuid& id) const
{
    for (const auto& candidate : m_tasks) {
        if (candidate->id == id)
            return candidate.get();
    }
    return nullptr;
}

DownloadTask* DownloadManager::taskAt(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_tasks.size()))
        return nullptr;
    return m_tasks.at(static_cast<size_t>(index)).get();
}

int DownloadManager::rowOf(const QUuid& id) const
{
    for (int index = 0; index < static_cast<int>(m_tasks.size()); ++index) {
        if (m_tasks.at(static_cast<size_t>(index))->id == id)
            return index;
    }
    return -1;
}

int DownloadManager::count() const
{
    return static_cast<int>(m_tasks.size());
}

QList<DownloadTask*> DownloadManager::tasks() const
{
    QList<DownloadTask*> result;
    result.reserve(static_cast<int>(m_tasks.size()));
    for (const auto& task : m_tasks)
        result.append(task.get());
    return result;
}

void DownloadManager::startTask(const QUuid& id)
{
    DownloadTask* target = task(id);
    if (!target || !target->canStart() || m_engines.contains(id))
        return;

    if (target->state == TaskState::Canceled) {
        target->downloadedBytes = 0;
        target->totalBytes = target->totalBytes > 0 ? target->totalBytes : -1;
    }
    target->state = TaskState::Queued;
    target->errorMessage.clear();
    target->speedBytesPerSecond = 0.0;
    emit taskUpdated(id);
    emit statsChanged();
    schedule();
}

void DownloadManager::startAll()
{
    for (auto& task : m_tasks) {
        if (task->canStart() && !m_engines.contains(task->id)) {
            if (task->state == TaskState::Canceled)
                task->downloadedBytes = 0;
            task->state = TaskState::Queued;
            task->errorMessage.clear();
            task->speedBytesPerSecond = 0.0;
            emit taskUpdated(task->id);
        }
    }
    emit statsChanged();
    schedule();
}

void DownloadManager::pauseTask(const QUuid& id)
{
    DownloadTask* target = task(id);
    if (!target)
        return;

    if (target->isLive) {
        emit message(QStringLiteral("Live recordings cannot be paused."));
        return;
    }

    if (DownloadEngine* engine = m_engines.value(id)) {
        if (target->state == TaskState::Preparing || target->state == TaskState::Downloading) {
            engine->pause();
            emit message(QStringLiteral("Pausing \"%1\"…").arg(target->displayName()));
        }
        return;
    }

    if (target->state == TaskState::Queued) {
        target->state = TaskState::Paused;
        emit taskUpdated(id);
        emit statsChanged();
    }
}

void DownloadManager::pauseAll()
{
    for (auto& task : m_tasks) {
        if (task->isLive)
            continue;
        if (task->state == TaskState::Queued) {
            task->state = TaskState::Paused;
            emit taskUpdated(task->id);
            continue;
        }
        if (DownloadEngine* engine = m_engines.value(task->id)) {
            if (task->state == TaskState::Preparing || task->state == TaskState::Downloading)
                engine->pause();
        }
    }
    emit statsChanged();
}

void DownloadManager::cancelTask(const QUuid& id)
{
    DownloadTask* target = task(id);
    if (!target)
        return;

    if (DownloadEngine* engine = m_engines.value(id)) {
        engine->cancel();
        return;
    }

    if (target->state == TaskState::Queued || target->state == TaskState::Paused) {
        target->state = TaskState::Canceled;
        target->speedBytesPerSecond = 0.0;
        target->errorMessage.clear();
        appendHistory(target);
        emit taskUpdated(id);
        emit statsChanged();
        if (!target->tempDirectory.isEmpty())
            QDir(target->tempDirectory).removeRecursively();
    }
}

void DownloadManager::removeAllFinished()
{
    std::vector<QUuid> finished;
    for (const auto& task : m_tasks) {
        if (task->state == TaskState::Completed
            || task->state == TaskState::Canceled
            || task->state == TaskState::Failed) {
            finished.push_back(task->id);
        }
    }
    for (const QUuid& id : finished)
        removeTask(id);
}

int DownloadManager::activeCount() const
{
    int result = 0;
    for (const auto& task : m_tasks) {
        if (task->isActive())
            ++result;
    }
    return result;
}

int DownloadManager::queuedCount() const
{
    int result = 0;
    for (const auto& task : m_tasks) {
        if (task->state == TaskState::Queued)
            ++result;
    }
    return result;
}

int DownloadManager::completedCount() const
{
    int result = 0;
    for (const auto& task : m_tasks) {
        if (task->state == TaskState::Completed)
            ++result;
    }
    return result;
}

double DownloadManager::totalSpeed() const
{
    double result = 0.0;
    for (const auto& task : m_tasks) {
        if (task->state == TaskState::Downloading)
            result += qMax(0.0, task->speedBytesPerSecond);
    }
    return result;
}

void DownloadManager::schedule()
{
    if (m_shuttingDown)
        return;

    while (static_cast<int>(m_engines.size()) < m_maxConcurrent) {
        DownloadTask* next = nullptr;
        for (auto& candidate : m_tasks) {
            if (candidate->state == TaskState::Queued
                && !m_engines.contains(candidate->id)) {
                next = candidate.get();
                break;
            }
        }
        if (!next)
            break;

        startTaskInternal(next);
    }
}

void DownloadManager::startTaskInternal(DownloadTask* task)
{
    if (!task || m_engines.contains(task->id))
        return;

    task->state = TaskState::Preparing;
    task->speedBytesPerSecond = 0.0;
    task->errorMessage.clear();
    emit taskUpdated(task->id);
    emit statsChanged();

    attachEngine(task);
}

void DownloadManager::attachEngine(DownloadTask* downloadTask)
{
    if (!downloadTask)
        return;

    const QUuid id = downloadTask->id;
    DownloadRequest request = downloadTask->toRequest();
    if (request.tempDirectory.isEmpty()) {
        request.tempDirectory = downloadTask->tempDirectory =
            defaultTempDirectory(id.toString(QUuid::WithoutBraces));
    }
    if (request.targetDirectory.isEmpty())
        request.targetDirectory = downloadTask->targetDirectory;

    DownloadEngine* engine = m_engineFactory(request, this);
    if (!engine) {
        downloadTask->state = TaskState::Failed;
        downloadTask->errorMessage =
            QStringLiteral("The download engine could not be created.");
        emit taskUpdated(id);
        emit taskFailed(id, downloadTask->errorMessage);
        appendHistory(downloadTask);
        emit statsChanged();
        return;
    }

    m_engines.insert(id, engine);

    connect(engine, &DownloadEngine::started, this, [this, id] {
        DownloadTask* current = task(id);
        if (!current)
            return;
        if (current->state == TaskState::Preparing)
            current->state = TaskState::Downloading;
        emit taskUpdated(id);
        emit statsChanged();
    });

    connect(engine, &DownloadEngine::progress, this,
            [this, id](qint64 received, qint64 total, double speed) {
        DownloadTask* current = task(id);
        if (!current || isTerminalState(current->state))
            return;

        current->downloadedBytes = qMax<qint64>(0, received);
        if (total > 0)
            current->totalBytes = total;
        current->speedBytesPerSecond = qMax(0.0, speed);
        if (current->state == TaskState::Preparing)
            current->state = TaskState::Downloading;
        emit taskUpdated(id);
    });

    connect(engine, &DownloadEngine::stageChanged, this, [this, id](const QString& stage) {
        DownloadTask* current = task(id);
        if (!current)
            return;
        if (stage.startsWith(QStringLiteral("Finalizing"))
            && (current->state == TaskState::Downloading
                || current->state == TaskState::Preparing)) {
            current->state = TaskState::Finalizing;
            current->speedBytesPerSecond = 0.0;
            emit taskUpdated(id);
            emit statsChanged();
        }
    });

    connect(engine, &DownloadEngine::finished, this,
            [this, id](const QString& filePath) { handleFinished(id, filePath); });
    connect(engine, &DownloadEngine::failed, this,
            [this, id](const QString& message) { handleFailed(id, message); });
    connect(engine, &DownloadEngine::paused, this,
            [this, id] { handlePaused(id); });
    connect(engine, &DownloadEngine::canceled, this,
            [this, id] { handleCanceled(id); });

    engine->start();
}

void DownloadManager::cleanupEngine(const QUuid& id)
{
    if (DownloadEngine* engine = m_engines.take(id)) {
        engine->disconnect(this);
        engine->deleteLater();
    }
}

void DownloadManager::handleFinished(const QUuid& id, const QString& filePath)
{
    DownloadTask* current = task(id);
    if (!current)
        return;

    current->filePath = filePath;
    current->state = TaskState::Completed;
    current->speedBytesPerSecond = 0.0;
    current->completedAt = QDateTime::currentDateTime();
    current->errorMessage.clear();

    // The merged container is chosen by yt-dlp/ffmpeg; show the real format.
    const QString finalSuffix = QFileInfo(filePath).suffix();
    if (!finalSuffix.isEmpty())
        current->extension = finalSuffix.toUpper();

    // yt-dlp reports progress for each stream separately (video, then audio).
    // The authoritative size is the final file produced by the merge.
    const qint64 finalSize = QFileInfo(filePath).size();
    if (finalSize > 0)
        current->totalBytes = finalSize;
    else if (current->downloadedBytes > 0)
        current->totalBytes = qMax(current->totalBytes, current->downloadedBytes);
    current->downloadedBytes = current->totalBytes > 0 ? current->totalBytes : 0;

    emit taskUpdated(id);
    appendHistory(current);
    cleanupEngine(id);
    emit taskCompleted(id, filePath);
    emit statsChanged();
    schedule();
}

void DownloadManager::handleFailed(const QUuid& id, const QString& message)
{
    DownloadTask* current = task(id);
    if (!current)
        return;

    current->state = TaskState::Failed;
    current->speedBytesPerSecond = 0.0;
    current->errorMessage = message;
    emit taskUpdated(id);
    appendHistory(current);
    cleanupEngine(id);
    emit taskFailed(id, message);
    emit statsChanged();
    schedule();
}

void DownloadManager::handlePaused(const QUuid& id)
{
    DownloadTask* current = task(id);
    if (!current)
        return;

    current->state = TaskState::Paused;
    current->speedBytesPerSecond = 0.0;
    emit taskUpdated(id);
    cleanupEngine(id);
    emit statsChanged();
    schedule();
}

void DownloadManager::handleCanceled(const QUuid& id)
{
    DownloadTask* current = task(id);
    if (!current)
        return;

    current->state = TaskState::Canceled;
    current->speedBytesPerSecond = 0.0;
    emit taskUpdated(id);
    appendHistory(current);
    cleanupEngine(id);
    emit statsChanged();
    schedule();
}

void DownloadManager::appendHistory(DownloadTask* task)
{
    if (!m_history || !task)
        return;

    HistoryEntry entry;
    entry.title = task->displayName();
    entry.url = task->url;
    entry.filePath = task->filePath;
    entry.format = task->extension;
    entry.quality = task->quality;
    entry.stateText = task->displayStateText();
    entry.totalBytes = task->totalBytes;
    entry.success = task->state == TaskState::Completed;
    entry.completedAt = task->completedAt.isValid()
        ? task->completedAt : QDateTime::currentDateTime();
    m_history->addEntry(entry);
    if (!m_history->save())
        Logging::warning(QStringLiteral("The history could not be saved."));
}

QString DownloadManager::defaultTempDirectory(const QString& id) const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (base.isEmpty())
        base = QDir::tempPath();
    return QDir(base).filePath(QStringLiteral("partials/%1").arg(id));
}

QJsonArray DownloadManager::sessionData() const
{
    QJsonArray result;
    for (const auto& task : m_tasks) {
        if (task->state != TaskState::Queued
            && task->state != TaskState::Paused
            && task->state != TaskState::Preparing
            && task->state != TaskState::Downloading
            && task->state != TaskState::Finalizing) {
            continue;
        }

        QJsonObject object = task->toJson();
        object.insert(QStringLiteral("state"), taskStateKey(TaskState::Paused));
        result.append(object);
    }
    return result;
}

bool DownloadManager::saveSessionToFile(const QString& path) const
{
    if (path.trimmed().isEmpty())
        return false;

    QDir().mkpath(QFileInfo(path).absolutePath());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("savedAt"), QDateTime::currentDateTime().toString(Qt::ISODate));
    root.insert(QStringLiteral("tasks"), sessionData());

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        Logging::warning(QStringLiteral("Could not save the session: %1").arg(path));
        return false;
    }
    return true;
}

int DownloadManager::loadSessionFromFile(const QString& path)
{
    QFile file(path);
    if (!file.exists())
        return 0;
    if (!file.open(QIODevice::ReadOnly)) {
        Logging::warning(QStringLiteral("Could not read the session: %1").arg(path));
        return 0;
    }

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        Logging::warning(QStringLiteral("Unreadable session: %1").arg(error.errorString()));
        return 0;
    }

    const QJsonArray entries = document.object().value(QStringLiteral("tasks")).toArray();
    int restored = 0;
    for (const QJsonValue& value : entries) {
        if (!value.isObject())
            continue;
        auto task = DownloadTask::fromJson(value.toObject());
        if (!task || !UrlValidator::isValidHttpUrl(task->url))
            continue;
        if (task->targetDirectory.trimmed().isEmpty())
            continue;
        if (task->state == TaskState::Completed
            || task->state == TaskState::Canceled) {
            continue;
        }
        if (!m_tasks.empty()) {
            bool duplicate = false;
            for (const auto& existing : m_tasks) {
                if (existing->id == task->id) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate)
                continue;
        }

        task->state = TaskState::Paused;
        task->speedBytesPerSecond = 0.0;
        task->errorMessage.clear();
        if (task->tempDirectory.trimmed().isEmpty())
            task->tempDirectory = defaultTempDirectory(task->id.toString(QUuid::WithoutBraces));
        if (task->title.trimmed().isEmpty())
            task->title = UrlValidator::fileNameFromUrl(task->url);

        const QUuid id = task->id;
        m_tasks.push_back(std::move(task));
        ++restored;
        emit taskAdded(id);
    }

    if (restored > 0) {
        emit statsChanged();
        Logging::info(QStringLiteral("%1 task(s) restored from the previous session.").arg(restored));
    }
    return restored;
}

void DownloadManager::prepareForShutdown()
{
    m_shuttingDown = true;

    for (auto& task : m_tasks) {
        if (!task->isActive())
            continue;
        task->state = TaskState::Paused;
        task->speedBytesPerSecond = 0.0;
        emit taskUpdated(task->id);
    }

    const QList<QUuid> ids = m_engines.keys();
    for (const QUuid& id : ids) {
        DownloadEngine* engine = m_engines.take(id);
        if (!engine)
            continue;
        engine->disconnect(this);
        engine->abortImmediately();
        engine->deleteLater();
    }

    emit statsChanged();
    m_shuttingDown = false;
}

} // namespace ytd
