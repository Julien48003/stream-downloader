#include "ytdownloader/core/DownloadTask.h"

#include <QJsonObject>
#include <QtTest>

using namespace ytd;

class TestTask : public QObject {
    Q_OBJECT
private slots:
    void stateKeys();
    void lifecycle();
    void jsonRoundTrip();
};

void TestTask::stateKeys()
{
    for (const TaskState state : { TaskState::Queued, TaskState::Preparing,
                                   TaskState::Downloading, TaskState::Paused,
                                   TaskState::Finalizing, TaskState::Completed,
                                   TaskState::Failed, TaskState::Canceled }) {
        QCOMPARE(taskStateFromKey(taskStateKey(state)), state);
        QVERIFY(!taskStateText(state).isEmpty());
    }
    QCOMPARE(taskStateFromKey(QStringLiteral("inconnu"), TaskState::Paused),
             TaskState::Paused);
    QVERIFY(isActiveState(TaskState::Downloading));
    QVERIFY(isActiveState(TaskState::Finalizing));
    QVERIFY(!isActiveState(TaskState::Paused));
    QVERIFY(isTerminalState(TaskState::Completed));
    QVERIFY(isTerminalState(TaskState::Failed));
    QVERIFY(isTerminalState(TaskState::Canceled));
}

void TestTask::lifecycle()
{
    DownloadRequest request;
    request.url = QStringLiteral("https://example.test/video.mp4");
    request.title = QStringLiteral("Exemple");
    request.selector = QStringLiteral("best");
    request.extension = QStringLiteral("MP4");
    request.quality = QStringLiteral("720p");
    request.kind = TaskKind::YtDlp;

    auto task = DownloadTask::fromRequest(request);
    QVERIFY(task != nullptr);
    QVERIFY(!task->id.isNull());
    QCOMPARE(task->state, TaskState::Queued);
    QVERIFY(task->canStart());
    QVERIFY(!task->canPause());
    QVERIFY(task->canCancel());

    task->state = TaskState::Downloading;
    QVERIFY(task->canPause());
    QVERIFY(task->canCancel());
    QVERIFY(!task->canStart());

    task->isLive = true;
    QVERIFY(!task->canPause());
    QCOMPARE(task->displayStateText(), QStringLiteral("Recording"));
    task->isLive = false;

    task->totalBytes = 200;
    task->downloadedBytes = 50;
    QCOMPARE(task->progressPercent(), 25);
    QCOMPARE(task->displayProgress(), QStringLiteral("25 %"));

    task->state = TaskState::Completed;
    QCOMPARE(task->progressPercent(), 100);
    QVERIFY(!task->canCancel());

    task->title.clear();
    QCOMPARE(task->displayName(), request.url);
}

void TestTask::jsonRoundTrip()
{
    DownloadRequest request;
    request.kind = TaskKind::DirectHttp;
    request.url = QStringLiteral("https://example.test/file.mp4");
    request.title = QStringLiteral("File");
    request.extension = QStringLiteral("MP4");
    request.quality = QStringLiteral("Original");
    request.targetDirectory = QStringLiteral("C:/Downloads");
    request.tempDirectory = QStringLiteral("C:/Temp/123");
    request.directFileName = QStringLiteral("file.mp4");
    request.expectedBytes = 123456;
    request.requiresFfmpeg = true;

    auto task = DownloadTask::fromRequest(request);
    task->state = TaskState::Paused;
    task->downloadedBytes = 456;
    task->speedBytesPerSecond = 1200.0;
    task->isLive = true;
    task->errorMessage = QStringLiteral("Test error");
    task->completedAt = QDateTime(QDate(2026, 5, 4), QTime(12, 0));

    const QJsonObject object = task->toJson();
    auto loaded = DownloadTask::fromJson(object);
    QVERIFY(loaded != nullptr);
    QCOMPARE(loaded->id, task->id);
    QCOMPARE(loaded->url, task->url);
    QCOMPARE(loaded->title, task->title);
    QCOMPARE(loaded->kind, TaskKind::DirectHttp);
    QCOMPARE(loaded->state, TaskState::Paused);
    QCOMPARE(loaded->downloadedBytes, 456);
    QCOMPARE(loaded->totalBytes, 123456);
    QVERIFY(loaded->isLive);
    QCOMPARE(loaded->targetDirectory, request.targetDirectory);
    QCOMPARE(loaded->directFileName, request.directFileName);
    QVERIFY(loaded->requiresFfmpeg);
    QCOMPARE(loaded->errorMessage, QStringLiteral("Test error"));
    QCOMPARE(loaded->completedAt, task->completedAt);

    QJsonObject invalid = object;
    invalid.remove(QStringLiteral("id"));
    QVERIFY(DownloadTask::fromJson(invalid) == nullptr);
}

QTEST_GUILESS_MAIN(TestTask)
#include "test_task.moc"
