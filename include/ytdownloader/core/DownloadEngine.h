#pragma once

#include <QObject>
#include <QString>

namespace ytd {

/// Asynchronous transfer engine. Implementations must never block the GUI thread.
class DownloadEngine : public QObject {
    Q_OBJECT
public:
    explicit DownloadEngine(QObject* parent = nullptr);
    ~DownloadEngine() override;

    virtual void start() = 0;
    virtual void pause() = 0;
    virtual void cancel() = 0;

    /// Stops synchronously, used when a task is removed. Keeps partial data
    /// unless the caller removes the task directory.
    virtual void abortImmediately();

signals:
    void started();
    void progress(qint64 receivedBytes, qint64 totalBytes, double bytesPerSecond);
    void stageChanged(const QString& stage);
    void finished(const QString& filePath);
    void paused();
    void canceled();
    void failed(const QString& message);
};

} // namespace ytd
