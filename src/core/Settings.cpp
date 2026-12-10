#include "ytdownloader/core/Settings.h"

#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/UrlValidator.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace ytd {
namespace {

QString fallbackDownloadDirectory()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (base.isEmpty())
        base = QDir::tempPath();
    return QDir(base).filePath(QStringLiteral("Stream Downloader"));
}

QString validatedDownloadDirectory(const QString& configured)
{
    if (!configured.trimmed().isEmpty()
        && UrlValidator::ensureWritableDirectory(configured)) {
        return QDir::cleanPath(configured);
    }

    const QString fallback = fallbackDownloadDirectory();
    if (UrlValidator::ensureWritableDirectory(fallback))
        return QDir::cleanPath(fallback);

    const QString temp = QDir(QDir::tempPath()).filePath(QStringLiteral("Stream Downloader"));
    UrlValidator::ensureWritableDirectory(temp);
    return QDir::cleanPath(temp);
}

} // namespace

Settings::Settings()
    : m_iniPath(defaultFilePath())
{
}

Settings::Settings(QString iniFilePath)
    : m_iniPath(std::move(iniFilePath))
{
    if (m_iniPath.isEmpty())
        m_iniPath = defaultFilePath();
}

QString Settings::defaultFilePath()
{
    // Keep preferences beside the history and session data in the
    // user's roaming profile.
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        directory = QDir(QDir::homePath()).filePath(QStringLiteral(".stream-downloader"));
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("settings.ini"));
}

QString Settings::defaultDownloadDirectory()
{
    return fallbackDownloadDirectory();
}

SettingsData Settings::load() const
{
    SettingsData data;
    data.downloadDirectory = fallbackDownloadDirectory();

    QSettings store(m_iniPath, QSettings::IniFormat);

    if (!QFileInfo::exists(m_iniPath)) {
        UrlValidator::ensureWritableDirectory(data.downloadDirectory);
        return data;
    }

    const QString configuredDirectory =
        store.value(QStringLiteral("general/downloadDirectory")).toString();
    data.downloadDirectory = validatedDownloadDirectory(
        configuredDirectory.isEmpty() ? data.downloadDirectory : configuredDirectory);

    data.maxConcurrent = store.value(QStringLiteral("general/maxConcurrent"), 3).toInt();
    data.maxConcurrent = qBound(1, data.maxConcurrent, 8);

    data.openFolderAfterDownload =
        store.value(QStringLiteral("general/openFolderAfterDownload"), false).toBool();
    data.confirmBeforeRemove =
        store.value(QStringLiteral("general/confirmBeforeRemove"), true).toBool();

    data.showToolBar = store.value(QStringLiteral("display/showToolBar"), true).toBool();
    data.showBottomPanel = store.value(QStringLiteral("display/showBottomPanel"), true).toBool();
    data.compactRows = store.value(QStringLiteral("display/compactRows"), false).toBool();
    data.windowGeometry = store.value(QStringLiteral("display/windowGeometry")).toByteArray();
    data.tableHeaderState = store.value(QStringLiteral("display/tableHeaderState")).toByteArray();

    return data;
}

bool Settings::save(const SettingsData& data) const
{
    QDir().mkpath(QFileInfo(m_iniPath).absolutePath());

    QSettings store(m_iniPath, QSettings::IniFormat);

    store.setValue(QStringLiteral("general/downloadDirectory"), data.downloadDirectory);
    store.setValue(QStringLiteral("general/maxConcurrent"), qBound(1, data.maxConcurrent, 8));
    store.setValue(QStringLiteral("general/openFolderAfterDownload"), data.openFolderAfterDownload);
    store.setValue(QStringLiteral("general/confirmBeforeRemove"), data.confirmBeforeRemove);
    store.setValue(QStringLiteral("general/language"), QStringLiteral("en"));

    store.setValue(QStringLiteral("display/showToolBar"), data.showToolBar);
    store.setValue(QStringLiteral("display/showBottomPanel"), data.showBottomPanel);
    store.setValue(QStringLiteral("display/compactRows"), data.compactRows);
    store.setValue(QStringLiteral("display/windowGeometry"), data.windowGeometry);
    store.setValue(QStringLiteral("display/tableHeaderState"), data.tableHeaderState);

    store.sync();
    if (store.status() != QSettings::NoError) {
        ytd::Logging::warning(QStringLiteral("Could not save settings to %1")
                                  .arg(m_iniPath));
        return false;
    }
    return true;
}

} // namespace ytd
