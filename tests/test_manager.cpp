#include "ytdownloader/core/DownloadEngine.h"
#include "ytdownloader/core/DownloadManager.h"
#include "ytdownloader/core/DownloadTask.h"
#include "ytdownloader/core/HistoryStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace ytd;

namespace {

struct EngineStats {
    int running = 0;
    int maxRunning = 0;
    int started = 0;
};

class FakeEngine : public DownloadEngine {
public:
    FakeEngine(DownloadRequest request, QObject* parent, EngineStats* stats)
        : DownloadEngine(parent)
        , m_request(std::move(request))
        , m_stats(stats)
    {
    }

    ~FakeEngine() override
    {
        if (!m_finished) {
            m_finished = true;
            --m_stats->running;
        }
    }

    void start() override
    {
        ++m_stats->started;
        ++m_stats->running;
        m_stats->maxRunning = qMax(m_stats->maxRunning, m_stats->running);
        emit started();
        QTimer::singleShot(5, this, [this] {
            if (!m_finished)
                emit progress(50, 100, 1024.0);
        });
        QTimer::singleShot(25, this, [this] {
            if (m_finished)
                return;
            m_finished = true;
            --m_stats->running;

            const QString path = QDir(m_request.targetDirectory)
                                     .filePath(m_request.title + QStringLiteral(".mp4"));
            QFile file(path);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(QByteArray(1024, 'x'));
                file.close();
            }
            emit finished(path);
        });
    }

    void pause() override
    {
        if (m_finished)
            return;
        m_finished = true;
        --m_stats->running;
        emit paused();
    }

    void cancel() override
    {
        if (m_finished)
            return;
        m_finished = true;
        --m_stats->running;
        emit canceled();
    }

    void abortImmediately() override
    {
        if (m_finished)
            return;
        m_finished = true;
        --m_stats->running;
    }

private:
    DownloadRequest m_request;
    EngineStats* m_stats = nullptr;
    bool m_finished = false;
};

class FailingEngine : public DownloadEngine {
public:
    explicit FailingEngine(QObject* parent = nullptr) : DownloadEngine(parent) {}

    void start() override
    {
        QTimer::singleShot(1, this, [this] {
            emit failed(QStringLiteral("Simulated test error."));
        });
    }
    void pause() override {}
    void cancel() override { emit canceled(); }
};

class SleepingEngine : public DownloadEngine {
public:
    explicit SleepingEngine(QObject* parent = nullptr) : DownloadEngine(parent) {}

    void start() override
    {
        emit started();
        emit progress(10, 100, 2048.0);
    }
    void pause() override { emit paused(); }
    void cancel() override { emit canceled(); }
};

DownloadRequest makeRequest(const QString& title, const QString& directory)
{
    DownloadRequest request;
    request.kind = TaskKind::DirectHttp;
    request.url = QStringLiteral("https://example.test/%1.mp4").arg(title);
    request.title = title;
    request.targetDirectory = directory;
    request.directFileName = title + QStringLiteral(".mp4");
    request.expectedBytes = 100;
    return request;
}

} // namespace

class TestManager : public QObject {
    Q_OBJECT
private slots:
    void concurrencyAndHistory();
    void failureIsReported();
    void sessionRoundTrip();
    void removeActiveTask();
};

void TestManager::concurrencyAndHistory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    EngineStats stats;
    HistoryStore history(QDir(directory.path()).filePath(QStringLiteral("history.json")));

    DownloadManager manager;
    manager.setHistoryStore(&history);
    manager.setMaxConcurrent(2);
    manager.setEngineFactory([&stats](const DownloadRequest& request, QObject* parent) {
        return new FakeEngine(request, parent, &stats);
    });

    for (int index = 0; index < 5; ++index) {
        DownloadTask* task = manager.addTask(
            makeRequest(QStringLiteral("task-%1").arg(index), directory.path()));
        QVERIFY(task != nullptr);
    }

    QTRY_VERIFY_WITH_TIMEOUT(manager.completedCount() == 5, 5000);
    QCOMPARE(manager.count(), 5);
    QCOMPARE(manager.activeCount(), 0);
    QCOMPARE(manager.totalSpeed(), 0.0);
    QCOMPARE(stats.started, 5);
    QCOMPARE(stats.maxRunning, 2);
    QCOMPARE(history.entries().size(), 5);
    QVERIFY(history.entries().first().success);

    for (DownloadTask* task : manager.tasks()) {
        QCOMPARE(task->state, TaskState::Completed);
        QVERIFY(QFileInfo::exists(task->filePath));
        QCOMPARE(task->totalBytes, 1024LL);
        QCOMPARE(QFileInfo(task->filePath).size(), 1024LL);
        QCOMPARE(history.entries().first().totalBytes, 1024LL);
    }
}

void TestManager::failureIsReported()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    HistoryStore history(QDir(directory.path()).filePath(QStringLiteral("history.json")));
    DownloadManager manager;
    manager.setHistoryStore(&history);
    manager.setEngineFactory([](const DownloadRequest&, QObject* parent) {
        return new FailingEngine(parent);
    });

    QSignalSpy failed(&manager, &DownloadManager::taskFailed);
    DownloadTask* task = manager.addTask(
        makeRequest(QStringLiteral("echec"), directory.path()));
    QVERIFY(task != nullptr);

    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 3000);
    QCOMPARE(task->state, TaskState::Failed);
    QVERIFY(task->errorMessage.contains(QStringLiteral("Simulated")));
    QCOMPARE(history.entries().size(), 1);
    QVERIFY(!history.entries().first().success);
}

void TestManager::sessionRoundTrip()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString sessionPath = QDir(directory.path()).filePath(QStringLiteral("session.json"));

    DownloadManager manager;
    manager.setMaxConcurrent(1);
    manager.setEngineFactory([](const DownloadRequest&, QObject* parent) {
        return new SleepingEngine(parent);
    });

    DownloadTask* first = manager.addTask(
        makeRequest(QStringLiteral("first"), directory.path()));
    DownloadTask* second = manager.addTask(
        makeRequest(QStringLiteral("second"), directory.path()));
    QVERIFY(first && second);
    QTRY_COMPARE_WITH_TIMEOUT(manager.activeCount(), 1, 2000);

    const QJsonArray data = manager.sessionData();
    QCOMPARE(data.size(), 2);
    for (const QJsonValue& value : data)
        QCOMPARE(value.toObject().value(QStringLiteral("state")).toString(),
                 QStringLiteral("paused"));

    manager.prepareForShutdown();
    QVERIFY(manager.saveSessionToFile(sessionPath));
    QVERIFY(QFile::exists(sessionPath));

    DownloadManager restored;
    QCOMPARE(restored.loadSessionFromFile(sessionPath), 2);
    QCOMPARE(restored.count(), 2);
    for (DownloadTask* task : restored.tasks())
        QCOMPARE(task->state, TaskState::Paused);
}

void TestManager::removeActiveTask()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    DownloadManager manager;
    manager.setMaxConcurrent(1);
    manager.setEngineFactory([](const DownloadRequest&, QObject* parent) {
        return new SleepingEngine(parent);
    });

    DownloadTask* task = manager.addTask(
        makeRequest(QStringLiteral("to-remove"), directory.path()));
    QVERIFY(task != nullptr);
    QTRY_COMPARE_WITH_TIMEOUT(manager.activeCount(), 1, 2000);

    const QUuid id = task->id;
    QVERIFY(manager.removeTask(id));
    QCOMPARE(manager.count(), 0);
    QTest::qWait(20);
}

QTEST_GUILESS_MAIN(TestManager)
#include "test_manager.moc"
