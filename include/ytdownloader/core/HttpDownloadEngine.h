#pragma once

#include "ytdownloader/core/DownloadEngine.h"
#include "ytdownloader/core/Types.h"

#include <QElapsedTimer>
#include <QFile>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

namespace ytd {

/// Direct HTTP(S) transfer engine with Range-based pause/resume.
class HttpDownloadEngine : public DownloadEngine {
    Q_OBJECT
public:
    explicit HttpDownloadEngine(DownloadRequest request, QObject* parent = nullptr);
    ~HttpDownloadEngine() override;

    void start() override;
    void pause() override;
    void cancel() override;
    void abortImmediately() override;

private:
    void handleMetadata();
    void handleReadyRead();
    void handleDownloadProgress(qint64 received, qint64 total);
    void handleFinished();
    void updateSpeed(qint64 absoluteReceived);
    void fail(const QString& message);
    QString resolveFileName() const;
    QString extensionForContentType(const QString& contentType) const;

    DownloadRequest m_request;
    QNetworkAccessManager* m_network = nullptr;
    QNetworkReply* m_reply = nullptr;
    QFile m_file;
    QString m_partPath;
    QString m_contentDisposition;
    QString m_contentType;
    QString m_finalPath;
    qint64 m_offset = 0;
    qint64 m_totalBytes = -1;
    qint64 m_receivedBytes = 0;
    qint64 m_lastSampleBytes = 0;
    QElapsedTimer m_sampleClock;
    double m_speed = 0.0;
    bool m_done = false;
    bool m_pauseRequested = false;
    bool m_cancelRequested = false;
};

} // namespace ytd
