#pragma once

#include <QByteArray>
#include <QString>

namespace ytd {

/// Persistent user preferences. Plain data so dialogs can edit a copy.
struct SettingsData {
    QString downloadDirectory;
    int maxConcurrent = 3;
    bool openFolderAfterDownload = false;
    bool confirmBeforeRemove = true;

    bool showToolBar = true;
    bool showBottomPanel = true;
    bool compactRows = false;

    QByteArray windowGeometry;
    QByteArray tableHeaderState;
};

/// Loads and saves SettingsData through QSettings (INI format).
class Settings {
public:
    Settings();
    explicit Settings(QString iniFilePath);

    SettingsData load() const;
    bool save(const SettingsData& data) const;

    QString filePath() const { return m_iniPath; }

    static QString defaultFilePath();
    static QString defaultDownloadDirectory();

private:
    QString m_iniPath;
};

} // namespace ytd
