#include "ytdownloader/ui/HistoryDialog.h"

#include "ytdownloader/core/Formatting.h"
#include "ytdownloader/core/HistoryStore.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace ytd {
namespace {

void revealInExplorer(const QString& filePath)
{
    if (filePath.isEmpty()) {
        return;
    }

    QFileInfo info(filePath);
    if (info.exists()) {
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                { QStringLiteral("/select,"),
                                  QDir::toNativeSeparators(info.absoluteFilePath()) });
    } else if (info.absoluteDir().exists()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
    }
}

} // namespace

HistoryDialog::HistoryDialog(HistoryStore* history, QWidget* parent)
    : QDialog(parent)
    , m_history(history)
{
    setWindowTitle(tr("Download History"));
    resize(880, 460);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto* header = new QLabel(
        tr("History of completed, failed and canceled downloads. "
           "Double-click a row to open the file when it still exists."),
        this);
    header->setWordWrap(true);
    QPalette muted = header->palette();
    muted.setColor(QPalette::WindowText, QColor(0x5c, 0x64, 0x6a));
    header->setPalette(muted);
    root->addWidget(header);

    m_table = new QTableWidget(0, 6, this);
    m_table->setHorizontalHeaderLabels(
        { tr("Date"), tr("Name"), tr("Format"), tr("Size"), tr("Status"), tr("Folder") });
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(24);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);
    root->addWidget(m_table, 1);

    m_emptyLabel = new QLabel(
        tr("No downloads in the history yet."), this);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    QPalette emptyPalette = m_emptyLabel->palette();
    emptyPalette.setColor(QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    m_emptyLabel->setPalette(emptyPalette);
    root->addWidget(m_emptyLabel);

    m_summaryLabel = new QLabel(this);
    root->addWidget(m_summaryLabel);

    auto* buttonsRow = new QHBoxLayout();
    m_openFileButton = new QPushButton(tr("Open File"), this);
    m_openFolderButton = new QPushButton(tr("Open Folder"), this);
    m_clearButton = new QPushButton(tr("Clear History"), this);
    for (QPushButton* button : { m_openFileButton, m_openFolderButton, m_clearButton })
        button->setAutoDefault(false);
    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, this);
    closeBox->button(QDialogButtonBox::Close)->setText(tr("Close"));
    buttonsRow->addWidget(m_openFileButton);
    buttonsRow->addWidget(m_openFolderButton);
    buttonsRow->addWidget(m_clearButton);
    buttonsRow->addStretch(1);
    buttonsRow->addWidget(closeBox);
    root->addLayout(buttonsRow);

    connect(closeBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_openFileButton, &QPushButton::clicked,
            this, &HistoryDialog::openSelectedFile);
    connect(m_openFolderButton, &QPushButton::clicked,
            this, &HistoryDialog::openSelectedFolder);
    connect(m_clearButton, &QPushButton::clicked,
            this, &HistoryDialog::clearHistory);
    connect(m_table, &QTableWidget::itemSelectionChanged,
            this, &HistoryDialog::updateButtons);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        openSelectedFile();
    });

    refresh();
}

void HistoryDialog::refresh()
{
    m_table->setRowCount(0);
    if (!m_history) {
        m_emptyLabel->setText(tr("History unavailable."));
        m_emptyLabel->show();
        m_clearButton->setEnabled(false);
        updateButtons();
        return;
    }

    const QList<HistoryEntry> entries = m_history->entries();
    m_table->setRowCount(entries.size());
    for (int row = 0; row < entries.size(); ++row) {
        const HistoryEntry& entry = entries.at(row);
        auto* dateItem = new QTableWidgetItem(Formatting::dateTime(entry.completedAt));
        auto* nameItem = new QTableWidgetItem(
            entry.title.isEmpty() ? entry.url : entry.title);
        auto* formatItem = new QTableWidgetItem(
            entry.format.isEmpty() ? QStringLiteral("—") : entry.format.toUpper());
        auto* sizeItem = new QTableWidgetItem(
            entry.totalBytes > 0 ? Formatting::bytes(entry.totalBytes) : QStringLiteral("—"));
        auto* stateItem = new QTableWidgetItem(
            entry.stateText.isEmpty()
                ? (entry.success ? tr("Completed") : tr("Failed"))
                : entry.stateText);
        auto* folderItem = new QTableWidgetItem();

        stateItem->setForeground(entry.success ? QColor(0x2f, 0x66, 0x38)
                                                : QColor(0x9a, 0x32, 0x2d));
        sizeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        dateItem->setTextAlignment(Qt::AlignCenter);
        stateItem->setTextAlignment(Qt::AlignCenter);

        const QString folder = entry.filePath.isEmpty()
            ? QString()
            : QFileInfo(entry.filePath).absolutePath();
        folderItem->setText(folder.isEmpty() ? QStringLiteral("—")
                                             : QDir::toNativeSeparators(folder));
        nameItem->setToolTip(entry.filePath.isEmpty() ? entry.url : entry.filePath);
        folderItem->setToolTip(folder);
        dateItem->setToolTip(entry.url);

        m_table->setItem(row, 0, dateItem);
        m_table->setItem(row, 1, nameItem);
        m_table->setItem(row, 2, formatItem);
        m_table->setItem(row, 3, sizeItem);
        m_table->setItem(row, 4, stateItem);
        m_table->setItem(row, 5, folderItem);
    }

    m_table->setVisible(entries.size() > 0);
    m_emptyLabel->setVisible(entries.isEmpty());
    m_summaryLabel->setText(tr("%1 entries - file: %2")
                                .arg(entries.size())
                                .arg(QDir::toNativeSeparators(m_history->filePath())));
    m_clearButton->setEnabled(!entries.isEmpty());
    updateButtons();
}

int HistoryDialog::selectedRow() const
{
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

void HistoryDialog::updateButtons()
{
    const int row = selectedRow();
    const bool hasSelection = row >= 0 && m_history
        && row < m_history->entries().size();
    m_openFolderButton->setEnabled(hasSelection);
    m_openFileButton->setEnabled(false);
    if (hasSelection) {
        const HistoryEntry& entry = m_history->entries().at(row);
        m_openFileButton->setEnabled(!entry.filePath.isEmpty()
                                     && QFileInfo::exists(entry.filePath));
    }
}

void HistoryDialog::openSelectedFile()
{
    const int row = selectedRow();
    if (!m_history || row < 0 || row >= m_history->entries().size())
        return;
    const HistoryEntry& entry = m_history->entries().at(row);
    if (QFileInfo::exists(entry.filePath))
        QDesktopServices::openUrl(QUrl::fromLocalFile(entry.filePath));
}

void HistoryDialog::openSelectedFolder()
{
    const int row = selectedRow();
    if (!m_history || row < 0 || row >= m_history->entries().size())
        return;
    revealInExplorer(m_history->entries().at(row).filePath);
}

void HistoryDialog::clearHistory()
{
    if (!m_history || m_history->entries().isEmpty())
        return;

    const auto answer = QMessageBox::question(
        this, tr("Clear History"),
        tr("Do you want to clear the entire download history?\n\n"
           "Downloaded files will not be deleted."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    m_history->clear();
    if (!m_history->save()) {
        QMessageBox::warning(this, tr("History"),
                             tr("The history was cleared in memory, but the file "
                                "could not be saved."));
    }
    refresh();
}

} // namespace ytd
