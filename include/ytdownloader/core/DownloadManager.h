#pragma once

#include "ytdownloader/core/DownloadTask.h"
#include "ytdownloader/core/Types.h"

#include <QHash>
#include <QJsonArray>
#include <QObject>
#include <QUuid>

#include <functional>
#include <memory>
#include <vector>

namespace ytd {

class DownloadEngine;
class HistoryStore;

/// Owns the task list, enforces the concurrency limit and persists sessions.
class DownloadManager : public QObject {
    Q_OBJECT
public:
    using EngineFactory = std::function<DownloadEngine*(const DownloadRequest&, QObject*)>;

    explicit DownloadManager(QObject* parent = nullptr);
    ~DownloadManager() override;

    void setEngineFactory(EngineFactory factory);
    void setHistoryStore(HistoryStore* history);

    void setMaxConcurrent(int maximum);
    int maxConcurrent() const { return m_maxConcurrent; }

    DownloadTask* addTask(const DownloadRequest& request);
    bool removeTask(const QUuid& id);

    DownloadTask* task(const QUuid& id) const;
    DownloadTask* taskAt(int index) const;
    int rowOf(const QUuid& id) const;
    int count() const;
    QList<DownloadTask*> tasks() const;

    void startTask(const QUuid& id);
    void startAll();
    void pauseTask(const QUuid& id);
    void pauseAll();
    void cancelTask(const QUuid& id);
    void removeAllFinished();

    int activeCount() const;
    int queuedCount() const;
    int completedCount() const;
    double totalSpeed() const;

    /// Serialises unfinished tasks, forcing active ones to the paused state.
    QJsonArray sessionData() const;
    bool saveSessionToFile(const QString& path) const;
    int loadSessionFromFile(const QString& path);

    /// Stops every engine while keeping partial files for the next launch.
    void prepareForShutdown();

signals:
    void taskAdded(const QUuid& id);
    void taskUpdated(const QUuid& id);
    void taskRemoved(const QUuid& id);
    void statsChanged();
    void taskCompleted(const QUuid& id, const QString& filePath);
    void taskFailed(const QUuid& id, const QString& message);
    void message(const QString& text);

private:
    void schedule();
    void startTaskInternal(DownloadTask* task);
    void attachEngine(DownloadTask* task);
    void cleanupEngine(const QUuid& id);
    void handleFinished(const QUuid& id, const QString& filePath);
    void handleFailed(const QUuid& id, const QString& message);
    void handlePaused(const QUuid& id);
    void handleCanceled(const QUuid& id);
    void appendHistory(DownloadTask* task);
    QString defaultTempDirectory(const QString& id) const;

    std::vector<std::unique_ptr<DownloadTask>> m_tasks;
    QHash<QUuid, DownloadEngine*> m_engines;
    EngineFactory m_engineFactory;
    HistoryStore* m_history = nullptr;
    int m_maxConcurrent = 3;
    bool m_shuttingDown = false;
};

} // namespace ytd
