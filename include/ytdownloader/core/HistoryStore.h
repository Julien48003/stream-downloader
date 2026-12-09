#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace ytd {

struct HistoryEntry {
    QString title;
    QString url;
    QString filePath;
    QString format;
    QString quality;
    QString stateText;
    qint64 totalBytes = -1;
    bool success = false;
    QDateTime completedAt;

    QJsonObject toJson() const;
    static HistoryEntry fromJson(const QJsonObject& object);
};

/// Persists completed, failed and cancelled tasks as a JSON document.
class HistoryStore {
public:
    explicit HistoryStore(QString filePath = defaultFilePath());

    bool load();
    bool save() const;

    void addEntry(const HistoryEntry& entry);
    void clear();
    void setMaxEntries(int maximum);
    int maxEntries() const { return m_maxEntries; }

    const QList<HistoryEntry>& entries() const { return m_entries; }
    QString filePath() const { return m_filePath; }

    static QString defaultFilePath();

private:
    QString m_filePath;
    QList<HistoryEntry> m_entries;
    int m_maxEntries = 200;
};

} // namespace ytd
