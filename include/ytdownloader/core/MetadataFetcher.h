#pragma once

#include "ytdownloader/core/Types.h"

#include <QByteArray>
#include <QObject>

class QProcess;
class QTimer;

namespace ytd {

/// Parses the JSON produced by `yt-dlp -J` and builds user-facing choices.
class MediaInfoParser {
public:
    static bool parse(const QByteArray& json, MediaInfo* info, QString* errorMessage);
    static QList<MediaFormat> buildFormatChoices(const MediaInfo& info,
                                                 const QByteArray& json,
                                                 double durationSeconds);
};

/// Runs yt-dlp asynchronously to resolve metadata. Never blocks the GUI.
class MetadataFetcher : public QObject {
    Q_OBJECT
public:
    explicit MetadataFetcher(QObject* parent = nullptr);
    ~MetadataFetcher() override;

    void fetch(const QString& url);
    void cancel();

signals:
    void finished(const ytd::MediaInfo& info);
    void failed(const QString& message);

private:
    void handleProcessFinished(int exitCode, int exitStatus);
    void handleProcessError(int error);
    void finishWithError(const QString& message);
    void stopProcess();

    QProcess* m_process = nullptr;
    QTimer* m_timeout = nullptr;
    QByteArray m_standardOutput;
    QByteArray m_standardError;
    QString m_url;
    bool m_done = true;
    bool m_canceled = false;
};

} // namespace ytd
