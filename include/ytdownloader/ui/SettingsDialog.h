#pragma once

#include "ytdownloader/core/Settings.h"

#include <QDialog>

class QCheckBox;
class QLineEdit;
class QSpinBox;
class QPushButton;
class QDialogButtonBox;

namespace ytd {

/// Classic modal preferences window backed by SettingsData.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(const SettingsData& current, QWidget* parent = nullptr);

    SettingsData result() const { return m_data; }

signals:
    void applied(const ytd::SettingsData& data);

private:
    void browseDirectory();
    void applyChanges();
    bool validateAndCollect();
    void acceptDialog();

    SettingsData m_data;
    QLineEdit* m_directoryEdit = nullptr;
    QSpinBox* m_concurrentSpin = nullptr;
    QCheckBox* m_openFolderCheck = nullptr;
    QCheckBox* m_confirmRemoveCheck = nullptr;
    QCheckBox* m_toolBarCheck = nullptr;
    QCheckBox* m_bottomPanelCheck = nullptr;
    QCheckBox* m_compactRowsCheck = nullptr;
    QDialogButtonBox* m_buttons = nullptr;
};

} // namespace ytd
