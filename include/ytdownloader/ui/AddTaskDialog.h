#pragma once

#include "ytdownloader/core/Settings.h"
#include "ytdownloader/core/Types.h"

#include <QDialog>
#include <QList>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QDialogButtonBox;

namespace ytd {

class MetadataFetcher;

/// Collects a URL, resolves its metadata and lets the user choose a format.
class AddTaskDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddTaskDialog(const SettingsData& settings, QWidget* parent = nullptr);
    ~AddTaskDialog() override;

    void setUrl(const QString& url);
    DownloadRequest request() const { return m_request; }

private:
    void analyzeUrl();
    void handleMetadata(const MediaInfo& info);
    void handleAnalysisError(const QString& message);
    void enterDirectFallback(const QString& reason);
    void populateFormats();
    void updateSelectionState();
    void updateDownloadButton();
    void setBusy(bool busy);
    void showError(const QString& message);
    void clearResults();
    void browseDirectory();
    void acceptDialog();
    QString currentNormalizedUrl() const;
    int selectedFormatIndex() const;

    SettingsData m_settings;
    QLineEdit* m_urlEdit = nullptr;
    QPushButton* m_analyzeButton = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_metaLabel = nullptr;
    QTableWidget* m_formatsTable = nullptr;
    QLineEdit* m_directoryEdit = nullptr;
    QPushButton* m_browseButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QDialogButtonBox* m_buttons = nullptr;
    QPushButton* m_downloadButton = nullptr;

    MetadataFetcher* m_fetcher = nullptr;
    MediaInfo m_info;
    QList<MediaFormat> m_formats;
    DownloadRequest m_request;
    QString m_analyzedUrl;
    bool m_analyzed = false;
    bool m_directFallback = false;
    bool m_busy = false;
    bool m_ffmpegAvailable = false;
};

} // namespace ytd
