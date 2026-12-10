#include "ytdownloader/ui/AddTaskDialog.h"

#include "ytdownloader/core/Formatting.h"
#include "ytdownloader/core/MetadataFetcher.h"
#include "ytdownloader/core/ToolResolver.h"
#include "ytdownloader/core/UrlValidator.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace ytd {
namespace {

constexpr int kFormatIndexRole = Qt::UserRole + 1;

QString formatSize(const MediaFormat& format)
{
    return format.approxBytes > 0 ? Formatting::bytes(format.approxBytes) : QStringLiteral("—");
}

} // namespace

AddTaskDialog::AddTaskDialog(const SettingsData& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(tr("Add Task"));
    setMinimumSize(680, 560);
    resize(720, 620);

    m_ffmpegAvailable = !ToolResolver::findFfmpeg().isEmpty();

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(12, 12, 12, 12);
    rootLayout->setSpacing(9);

    // URL -----------------------------------------------------------------
    auto* urlGroup = new QGroupBox(tr("Video or Stream URL"), this);
    auto* urlLayout = new QHBoxLayout(urlGroup);
    urlLayout->setContentsMargins(9, 9, 9, 9);
    urlLayout->setSpacing(6);
    m_urlEdit = new QLineEdit(urlGroup);
    m_urlEdit->setPlaceholderText(
        QStringLiteral("https://www.youtube.com/...  |  https://www.twitch.tv/...  |  https://kick.com/..."));
    m_urlEdit->setClearButtonEnabled(true);
    m_analyzeButton = new QPushButton(tr("Analyze"), urlGroup);
    m_analyzeButton->setAutoDefault(false);
    urlLayout->addWidget(m_urlEdit, 1);
    urlLayout->addWidget(m_analyzeButton);
    rootLayout->addWidget(urlGroup);

    // Media information ----------------------------------------------------
    auto* infoGroup = new QGroupBox(tr("Information"), this);
    auto* infoLayout = new QVBoxLayout(infoGroup);
    infoLayout->setContentsMargins(9, 9, 9, 9);
    infoLayout->setSpacing(3);
    m_titleLabel = new QLabel(tr("No analysis performed."), infoGroup);
    QFont titleFont = m_titleLabel->font();
    titleFont.setBold(true);
    titleFont.setPointSizeF(titleFont.pointSizeF() + 1.0);
    m_titleLabel->setFont(titleFont);
    m_titleLabel->setWordWrap(true);
    m_metaLabel = new QLabel(QString(), infoGroup);
    m_metaLabel->setWordWrap(true);
    QPalette mutedPalette = m_metaLabel->palette();
    mutedPalette.setColor(QPalette::WindowText, QColor(0x5c, 0x64, 0x6a));
    m_metaLabel->setPalette(mutedPalette);
    infoLayout->addWidget(m_titleLabel);
    infoLayout->addWidget(m_metaLabel);
    rootLayout->addWidget(infoGroup);

    // Formats --------------------------------------------------------------
    auto* formatGroup = new QGroupBox(tr("Format and Quality"), this);
    auto* formatLayout = new QVBoxLayout(formatGroup);
    formatLayout->setContentsMargins(9, 9, 9, 9);
    formatLayout->setSpacing(5);
    m_formatsTable = new QTableWidget(0, 3, formatGroup);
    m_formatsTable->setHorizontalHeaderLabels(
        { tr("Format"), tr("Quality"), tr("Estimated Size") });
    m_formatsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_formatsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_formatsTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_formatsTable->horizontalHeader()->setStretchLastSection(false);
    m_formatsTable->verticalHeader()->setVisible(false);
    m_formatsTable->verticalHeader()->setDefaultSectionSize(22);
    m_formatsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_formatsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_formatsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_formatsTable->setAlternatingRowColors(true);
    m_formatsTable->setShowGrid(false);
    m_formatsTable->setMinimumHeight(160);
    formatLayout->addWidget(m_formatsTable);
    rootLayout->addWidget(formatGroup, 1);

    // Destination ----------------------------------------------------------
    auto* destinationGroup = new QGroupBox(tr("Destination Folder"), this);
    auto* destinationLayout = new QHBoxLayout(destinationGroup);
    destinationLayout->setContentsMargins(9, 9, 9, 9);
    destinationLayout->setSpacing(6);
    m_directoryEdit = new QLineEdit(settings.downloadDirectory, destinationGroup);
    m_browseButton = new QPushButton(tr("Browse…"), destinationGroup);
    m_browseButton->setAutoDefault(false);
    destinationLayout->addWidget(m_directoryEdit, 1);
    destinationLayout->addWidget(m_browseButton);
    rootLayout->addWidget(destinationGroup);

    // Legal notice and status ---------------------------------------------
    auto* notice = new QLabel(
        tr("Download only content you own or are authorized to download. "
           "Stream Downloader does not bypass technical protection or access restrictions."),
        this);
    notice->setWordWrap(true);
    notice->setToolTip(tr("You are responsible for complying with the source site's "
                          "terms of use and copyright law."));
    QPalette noticePalette = notice->palette();
    noticePalette.setColor(QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    notice->setPalette(noticePalette);
    rootLayout->addWidget(notice);

    m_statusLabel = new QLabel(QString(), this);
    m_statusLabel->setWordWrap(true);
    rootLayout->addWidget(m_statusLabel);

    m_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_downloadButton = m_buttons->addButton(tr("Download"), QDialogButtonBox::AcceptRole);
    m_downloadButton->setDefault(true);
    m_downloadButton->setEnabled(false);
    m_buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    rootLayout->addWidget(m_buttons);

    connect(m_analyzeButton, &QPushButton::clicked, this, &AddTaskDialog::analyzeUrl);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &AddTaskDialog::analyzeUrl);
    connect(m_urlEdit, &QLineEdit::textChanged, this, [this] {
        if (m_directFallback)
            return;
        if (m_analyzed && currentNormalizedUrl() != m_analyzedUrl) {
            m_analyzed = false;
            m_formatsTable->setEnabled(false);
            showError(tr("The address changed. Click Analyze to refresh "
                         "the available formats."));
        }
        updateDownloadButton();
    });
    connect(m_browseButton, &QPushButton::clicked, this, &AddTaskDialog::browseDirectory);
    connect(m_formatsTable, &QTableWidget::itemSelectionChanged,
            this, &AddTaskDialog::updateSelectionState);
    connect(m_buttons, &QDialogButtonBox::accepted, this, &AddTaskDialog::acceptDialog);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    m_fetcher = new MetadataFetcher(this);
    connect(m_fetcher, &MetadataFetcher::finished, this, [this](const MediaInfo& info) {
        if (m_urlEdit->text().trimmed().isEmpty())
            return;
        if (currentNormalizedUrl() != m_analyzedUrl)
            return;
        handleMetadata(info);
    });
    connect(m_fetcher, &MetadataFetcher::failed, this, [this](const QString& message) {
        if (currentNormalizedUrl() != m_analyzedUrl)
            return;
        handleAnalysisError(message);
    });

    const QString clipboard = QApplication::clipboard()->text().trimmed();
    if (UrlValidator::isValidHttpUrl(clipboard))
        m_urlEdit->setPlaceholderText(clipboard.left(120));
}

AddTaskDialog::~AddTaskDialog()
{
    if (m_fetcher)
        m_fetcher->cancel();
}

void AddTaskDialog::setUrl(const QString& url)
{
    m_urlEdit->setText(url);
    m_urlEdit->setFocus();
    m_urlEdit->setCursorPosition(m_urlEdit->text().size());
}

QString AddTaskDialog::currentNormalizedUrl() const
{
    return UrlValidator::normalized(m_urlEdit->text());
}

void AddTaskDialog::analyzeUrl()
{
    const QString url = currentNormalizedUrl();
    if (!UrlValidator::isValidHttpUrl(url)) {
        clearResults();
        showError(tr("Enter a valid HTTP or HTTPS address."));
        m_urlEdit->setFocus();
        return;
    }

    m_urlEdit->setText(url);
    m_analyzedUrl = url;
    m_analyzed = false;
    m_directFallback = false;
    clearResults();
    setBusy(true);
    m_titleLabel->setText(tr("Analyzing…"));
    m_metaLabel->setText(tr("Retrieving information and available formats."));
    m_formatsTable->setEnabled(false);

    m_fetcher->fetch(url);
}

void AddTaskDialog::setBusy(bool busy)
{
    m_busy = busy;
    m_analyzeButton->setEnabled(!busy);
    m_analyzeButton->setText(busy ? tr("Analyzing…") : tr("Analyze"));
    m_urlEdit->setEnabled(!busy);
    m_browseButton->setEnabled(!busy);
    updateDownloadButton();
}

void AddTaskDialog::clearResults()
{
    m_formats.clear();
    m_info = MediaInfo();
    m_directFallback = false;
    m_formatsTable->clearContents();
    m_formatsTable->setRowCount(0);
    m_formatsTable->setEnabled(true);
    m_titleLabel->setText(tr("No analysis performed."));
    m_metaLabel->clear();
    m_statusLabel->clear();
    m_statusLabel->setStyleSheet(QString());
    updateDownloadButton();
}

void AddTaskDialog::handleMetadata(const MediaInfo& info)
{
    setBusy(false);
    m_info = info;
    m_formats = info.formats;
    m_directFallback = false;
    m_analyzed = true;

    m_titleLabel->setText(info.title);
    QStringList details;
    if (!info.platform.isEmpty())
        details << tr("Platform: %1").arg(info.platform);
    if (!info.uploader.isEmpty())
        details << tr("Channel: %1").arg(info.uploader);
    if (info.durationSeconds > 0)
        details << tr("Duration: %1").arg(Formatting::duration(info.durationSeconds));
    if (info.isLive)
        details << tr("LIVE STREAM");
    details << tr("%1 format(s) available").arg(info.formats.size());
    m_metaLabel->setText(details.join(QStringLiteral("   ·   ")));

    populateFormats();

    m_statusLabel->setStyleSheet(QString());
    m_statusLabel->setText(info.isLive
        ? tr("Live stream detected. Select a format, then click Download. "
             "Recording continues until the stream ends or you cancel the task; "
             "pausing is unavailable.")
        : tr("Select a format, then click Download."));
    m_formatsTable->setEnabled(true);
    updateDownloadButton();
    m_formatsTable->setFocus();
}

void AddTaskDialog::populateFormats()
{
    m_formatsTable->clearContents();
    m_formatsTable->setRowCount(m_formats.size());

    int firstEnabled = -1;
    for (int row = 0; row < m_formats.size(); ++row) {
        const MediaFormat& format = m_formats.at(row);
        const bool unavailable = format.requiresFfmpeg && !m_ffmpegAvailable;

        auto* formatItem = new QTableWidgetItem(format.extension);
        auto* qualityItem = new QTableWidgetItem(format.quality);
        auto* sizeItem = new QTableWidgetItem(formatSize(format));
        sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);

        QString tooltip = format.note;
        if (unavailable) {
            tooltip = tr("This format requires ffmpeg, which is missing. "
                         "See Tools > Check Components.");
            qualityItem->setText(format.quality + tr(" (ffmpeg required)"));
        }

        formatItem->setData(kFormatIndexRole, row);
        if (!tooltip.isEmpty()) {
            formatItem->setToolTip(tooltip);
            qualityItem->setToolTip(tooltip);
        }

        if (unavailable) {
            formatItem->setFlags(Qt::NoItemFlags);
            qualityItem->setFlags(Qt::NoItemFlags);
            sizeItem->setFlags(Qt::NoItemFlags);
            QColor gray(0x99, 0x99, 0x99);
            formatItem->setForeground(gray);
            qualityItem->setForeground(gray);
            sizeItem->setForeground(gray);
        } else if (firstEnabled < 0) {
            firstEnabled = row;
        }

        m_formatsTable->setItem(row, 0, formatItem);
        m_formatsTable->setItem(row, 1, qualityItem);
        m_formatsTable->setItem(row, 2, sizeItem);
    }

    if (firstEnabled >= 0) {
        m_formatsTable->selectRow(firstEnabled);
        m_formatsTable->setCurrentCell(firstEnabled, 1);
    } else {
        m_downloadButton->setEnabled(false);
        showError(tr("No format can be used: ffmpeg is required but missing."));
    }
}

void AddTaskDialog::handleAnalysisError(const QString& message)
{
    setBusy(false);
    m_analyzed = false;

    if (UrlValidator::looksLikeDirectMedia(m_analyzedUrl)) {
        enterDirectFallback(message);
        return;
    }

    m_titleLabel->setText(tr("Analysis Failed"));
    m_metaLabel->clear();
    m_formats.clear();
    m_formatsTable->clearContents();
    m_formatsTable->setRowCount(0);
    showError(message);
    updateDownloadButton();
}

void AddTaskDialog::enterDirectFallback(const QString& reason)
{
    m_directFallback = true;
    m_analyzed = true;
    m_info = MediaInfo();
    m_info.url = m_analyzedUrl;
    m_info.title = UrlValidator::fileNameFromUrl(m_analyzedUrl);

    MediaFormat direct;
    const QString suffix = QFileInfo(UrlValidator::fileNameFromUrl(m_analyzedUrl)).suffix();
    direct.extension = suffix.isEmpty() ? QStringLiteral("FILE") : suffix.toUpper();
    direct.quality = tr("Direct file");
    direct.note = tr("The link points directly to a media file.");
    m_formats = { direct };

    m_titleLabel->setText(m_info.title);
    m_metaLabel->setText(tr("Direct link detected. Detailed information is not "
                            "available."));
    populateFormats();
    m_formatsTable->setEnabled(true);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #7a5a00;"));
    m_statusLabel->setText(
        tr("The analysis engine could not process this address (%1). "
           "The file may still be downloadable directly if it is accessible.")
            .arg(reason));
    updateDownloadButton();
}

void AddTaskDialog::updateSelectionState()
{
    updateDownloadButton();
}

void AddTaskDialog::updateDownloadButton()
{
    const bool ready = m_analyzed
        && !m_busy
        && !m_analyzedUrl.isEmpty()
        && currentNormalizedUrl() == m_analyzedUrl
        && selectedFormatIndex() >= 0;
    if (m_downloadButton)
        m_downloadButton->setEnabled(ready);
}

int AddTaskDialog::selectedFormatIndex() const
{
    if (!m_formatsTable || m_formatsTable->selectionModel() == nullptr)
        return -1;
    const QModelIndexList selected = m_formatsTable->selectionModel()->selectedRows();
    if (selected.isEmpty())
        return -1;
    const QTableWidgetItem* item = m_formatsTable->item(selected.first().row(), 0);
    if (!item)
        return -1;
    if (!(item->flags() & Qt::ItemIsEnabled))
        return -1;
    return item->data(kFormatIndexRole).toInt();
}

void AddTaskDialog::showError(const QString& message)
{
    m_statusLabel->setStyleSheet(QStringLiteral("color: #9a322d;"));
    m_statusLabel->setText(message);
}

void AddTaskDialog::browseDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("Choose Destination Folder"), m_directoryEdit->text(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (!directory.isEmpty())
        m_directoryEdit->setText(QDir::toNativeSeparators(directory));
}

void AddTaskDialog::acceptDialog()
{
    if (!m_analyzed || m_busy) {
        showError(tr("Analyze the address before downloading."));
        return;
    }
    if (currentNormalizedUrl() != m_analyzedUrl) {
        showError(tr("The address changed. Click Analyze again."));
        return;
    }

    const int formatIndex = selectedFormatIndex();
    if (formatIndex < 0 || formatIndex >= m_formats.size()) {
        showError(tr("Select a format in the list."));
        return;
    }
    const MediaFormat& format = m_formats.at(formatIndex);
    if (format.requiresFfmpeg && !m_ffmpegAvailable) {
        showError(tr("ffmpeg is required for this format but is missing."));
        return;
    }

    QString directory = m_directoryEdit->text().trimmed();
    if (directory.isEmpty()) {
        showError(tr("Choose a destination folder."));
        return;
    }
    directory = QDir::cleanPath(directory);
    if (!UrlValidator::ensureWritableDirectory(directory)) {
        QMessageBox::warning(
            this, tr("Folder Unavailable"),
            tr("The following folder cannot be used:\n%1\n\n"
               "Choose another folder or check your permissions.")
                .arg(directory));
        return;
    }

    DownloadRequest request;
    request.url = m_analyzedUrl;
    request.title = m_info.title;
    request.targetDirectory = directory;
    request.extension = format.extension;
    request.quality = format.quality;
    request.expectedBytes = format.approxBytes;
    request.requiresFfmpeg = format.requiresFfmpeg;
    request.isLive = m_info.isLive;

    if (m_directFallback) {
        request.kind = TaskKind::DirectHttp;
        request.selector.clear();
        request.directFileName = UrlValidator::fileNameFromUrl(m_analyzedUrl);
        request.expectedBytes = -1;
    } else {
        request.kind = TaskKind::YtDlp;
        request.selector = format.selector;
        request.audioOnly = format.audioOnly;
        request.convertAudio = format.convertAudio;
        request.audioFormat = format.audioFormat;
    }

    m_request = request;
    accept();
}

} // namespace ytd
