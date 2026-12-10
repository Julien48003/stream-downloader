#include "ytdownloader/ui/SettingsDialog.h"

#include "ytdownloader/core/UrlValidator.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace ytd {

SettingsDialog::SettingsDialog(const SettingsData& current, QWidget* parent)
    : QDialog(parent)
    , m_data(current)
{
    setWindowTitle(tr("Settings"));
    setMinimumWidth(520);
    resize(560, 470);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(9);

    // Downloads ------------------------------------------------------------
    auto* downloadsGroup = new QGroupBox(tr("Downloads"), this);
    auto* downloadsLayout = new QVBoxLayout(downloadsGroup);
    downloadsLayout->setContentsMargins(9, 9, 9, 9);
    downloadsLayout->setSpacing(6);

    auto* destinationRow = new QHBoxLayout();
    destinationRow->setSpacing(6);
    auto* destinationLabel = new QLabel(tr("Default folder:"), downloadsGroup);
    m_directoryEdit = new QLineEdit(current.downloadDirectory, downloadsGroup);
    auto* browse = new QPushButton(tr("Browse…"), downloadsGroup);
    browse->setAutoDefault(false);
    destinationRow->addWidget(destinationLabel);
    destinationRow->addWidget(m_directoryEdit, 1);
    destinationRow->addWidget(browse);
    downloadsLayout->addLayout(destinationRow);

    auto* concurrentRow = new QHBoxLayout();
    concurrentRow->setSpacing(6);
    auto* concurrentLabel = new QLabel(tr("Simultaneous tasks:"), downloadsGroup);
    m_concurrentSpin = new QSpinBox(downloadsGroup);
    m_concurrentSpin->setRange(1, 8);
    m_concurrentSpin->setValue(current.maxConcurrent);
    m_concurrentSpin->setFixedWidth(65);
    auto* hint = new QLabel(tr("(1 to 8)"), downloadsGroup);
    QPalette hintPalette = hint->palette();
    hintPalette.setColor(QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    hint->setPalette(hintPalette);
    concurrentRow->addWidget(concurrentLabel);
    concurrentRow->addWidget(m_concurrentSpin);
    concurrentRow->addWidget(hint);
    concurrentRow->addStretch(1);
    downloadsLayout->addLayout(concurrentRow);

    m_openFolderCheck = new QCheckBox(
        tr("Open folder when a download finishes"), downloadsGroup);
    m_openFolderCheck->setChecked(current.openFolderAfterDownload);
    downloadsLayout->addWidget(m_openFolderCheck);

    m_confirmRemoveCheck = new QCheckBox(
        tr("Ask for confirmation before removing a task"), downloadsGroup);
    m_confirmRemoveCheck->setChecked(current.confirmBeforeRemove);
    downloadsLayout->addWidget(m_confirmRemoveCheck);

    root->addWidget(downloadsGroup);

    // Display --------------------------------------------------------------
    auto* displayGroup = new QGroupBox(tr("Display"), this);
    auto* displayLayout = new QVBoxLayout(displayGroup);
    displayLayout->setContentsMargins(9, 9, 9, 9);
    displayLayout->setSpacing(5);
    m_toolBarCheck = new QCheckBox(tr("Show toolbar"), displayGroup);
    m_toolBarCheck->setChecked(current.showToolBar);
    m_bottomPanelCheck = new QCheckBox(tr("Show bottom panel"), displayGroup);
    m_bottomPanelCheck->setChecked(current.showBottomPanel);
    m_compactRowsCheck = new QCheckBox(tr("Use compact rows"), displayGroup);
    m_compactRowsCheck->setChecked(current.compactRows);
    displayLayout->addWidget(m_toolBarCheck);
    displayLayout->addWidget(m_bottomPanelCheck);
    displayLayout->addWidget(m_compactRowsCheck);
    root->addWidget(displayGroup);

    // Language -------------------------------------------------------------
    auto* languageGroup = new QGroupBox(tr("Language"), this);
    auto* languageLayout = new QHBoxLayout(languageGroup);
    languageLayout->setContentsMargins(9, 9, 9, 9);
    auto* languageValue = new QLabel(tr("English (United States)"), languageGroup);
    auto* languageHint = new QLabel(
        tr("The Stream Downloader interface is available in English."), languageGroup);
    QPalette languagePalette = languageHint->palette();
    languagePalette.setColor(QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    languageHint->setPalette(languagePalette);
    languageLayout->addWidget(languageValue);
    languageLayout->addSpacing(12);
    languageLayout->addWidget(languageHint, 1);
    root->addWidget(languageGroup);

    auto* legal = new QLabel(
        tr("Settings are saved in an INI file and kept "
           "between restarts."),
        this);
    legal->setWordWrap(true);
    QPalette legalPalette = legal->palette();
    legalPalette.setColor(QPalette::WindowText, QColor(0x6a, 0x6a, 0x6a));
    legal->setPalette(legalPalette);
    root->addWidget(legal);
    root->addStretch(1);

    m_buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    m_buttons->button(QDialogButtonBox::Ok)->setText(tr("OK"));
    m_buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    m_buttons->button(QDialogButtonBox::Apply)->setText(tr("Apply"));
    root->addWidget(m_buttons);

    connect(browse, &QPushButton::clicked, this, &SettingsDialog::browseDirectory);
    connect(m_buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::acceptDialog);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SettingsDialog::applyChanges);
}

void SettingsDialog::browseDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("Choose Default Download Folder"), m_directoryEdit->text(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontUseNativeDialog);
    if (!directory.isEmpty())
        m_directoryEdit->setText(QDir::toNativeSeparators(directory));
}

bool SettingsDialog::validateAndCollect()
{
    const QString directory = m_directoryEdit->text().trimmed();
    if (directory.isEmpty()) {
        QMessageBox::warning(this, tr("Folder Missing"),
                             tr("Choose a default download folder."));
        m_directoryEdit->setFocus();
        return false;
    }
    if (!UrlValidator::ensureWritableDirectory(directory)) {
        QMessageBox::warning(
            this, tr("Folder Unavailable"),
            tr("The following folder cannot be used:\n%1\n\n"
               "Choose an existing folder with write access.").arg(directory));
        m_directoryEdit->setFocus();
        return false;
    }

    m_data.downloadDirectory = QDir::cleanPath(directory);
    m_data.maxConcurrent = m_concurrentSpin->value();
    m_data.openFolderAfterDownload = m_openFolderCheck->isChecked();
    m_data.confirmBeforeRemove = m_confirmRemoveCheck->isChecked();
    m_data.showToolBar = m_toolBarCheck->isChecked();
    m_data.showBottomPanel = m_bottomPanelCheck->isChecked();
    m_data.compactRows = m_compactRowsCheck->isChecked();
    return true;
}

void SettingsDialog::applyChanges()
{
    if (!validateAndCollect())
        return;
    emit applied(m_data);
}

void SettingsDialog::acceptDialog()
{
    if (!validateAndCollect())
        return;
    accept();
}

} // namespace ytd
