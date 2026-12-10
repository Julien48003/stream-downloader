#include "ytdownloader/core/HistoryStore.h"

#include "ytdownloader/core/Logging.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

namespace ytd {

QJsonObject HistoryEntry::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("title"), title);
    object.insert(QStringLiteral("url"), url);
    object.insert(QStringLiteral("filePath"), filePath);
    object.insert(QStringLiteral("format"), format);
    object.insert(QStringLiteral("quality"), quality);
    object.insert(QStringLiteral("stateText"), stateText);
    object.insert(QStringLiteral("totalBytes"), static_cast<double>(totalBytes));
    object.insert(QStringLiteral("success"), success);
    object.insert(QStringLiteral("completedAt"), completedAt.toString(Qt::ISODate));
    return object;
}

HistoryEntry HistoryEntry::fromJson(const QJsonObject& object)
{
    HistoryEntry entry;
    entry.title = object.value(QStringLiteral("title")).toString();
    entry.url = object.value(QStringLiteral("url")).toString();
    entry.filePath = object.value(QStringLiteral("filePath")).toString();
    entry.format = object.value(QStringLiteral("format")).toString();
    entry.quality = object.value(QStringLiteral("quality")).toString();
    entry.stateText = object.value(QStringLiteral("stateText")).toString();
    entry.totalBytes = static_cast<qint64>(object.value(QStringLiteral("totalBytes")).toDouble(-1));
    entry.success = object.value(QStringLiteral("success")).toBool(false);
    entry.completedAt = QDateTime::fromString(
        object.value(QStringLiteral("completedAt")).toString(), Qt::ISODate);
    return entry;
}

HistoryStore::HistoryStore(QString filePath)
    : m_filePath(std::move(filePath))
{
    if (m_filePath.isEmpty())
        m_filePath = defaultFilePath();
}

QString HistoryStore::defaultFilePath()
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        directory = QDir(QDir::homePath()).filePath(QStringLiteral(".stream-downloader"));
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("history.json"));
}

bool HistoryStore::load()
{
    m_entries.clear();

    QFile file(m_filePath);
    if (!file.exists())
        return true;

    if (!file.open(QIODevice::ReadOnly)) {
        Logging::warning(QStringLiteral("Could not read history: %1").arg(m_filePath));
        return false;
    }

    const QByteArray payload = file.readAll();
    file.close();

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(payload, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        Logging::warning(QStringLiteral("Unreadable history file (%1). A backup was kept.")
                             .arg(error.errorString()));
        const QString backup = m_filePath + QStringLiteral(".corrupt");
        QFile::remove(backup);
        QFile::rename(m_filePath, backup);
        return false;
    }

    const QJsonArray entries = document.object().value(QStringLiteral("entries")).toArray();
    for (const QJsonValue& value : entries) {
        if (!value.isObject())
            continue;
        HistoryEntry entry = HistoryEntry::fromJson(value.toObject());
        if (entry.title.isEmpty() && entry.url.isEmpty())
            continue;
        m_entries.append(entry);
        if (m_entries.size() >= m_maxEntries)
            break;
    }

    return true;
}

bool HistoryStore::save() const
{
    QDir().mkpath(QFileInfo(m_filePath).absolutePath());

    QJsonArray entries;
    for (const HistoryEntry& entry : m_entries)
        entries.append(entry.toJson());

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("entries"), entries);

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        Logging::warning(QStringLiteral("Could not write history: %1").arg(m_filePath));
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        Logging::warning(QStringLiteral("Could not finalize history: %1").arg(m_filePath));
        return false;
    }
    return true;
}

void HistoryStore::addEntry(const HistoryEntry& entry)
{
    HistoryEntry copy = entry;
    if (!copy.completedAt.isValid())
        copy.completedAt = QDateTime::currentDateTime();
    m_entries.prepend(copy);
    while (m_entries.size() > m_maxEntries)
        m_entries.removeLast();
}

void HistoryStore::clear()
{
    m_entries.clear();
}

void HistoryStore::setMaxEntries(int maximum)
{
    m_maxEntries = qBound(10, maximum, 5000);
    while (m_entries.size() > m_maxEntries)
        m_entries.removeLast();
}

} // namespace ytd
