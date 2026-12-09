#pragma once

#include <QDialog>

class QTableWidget;
class QPushButton;
class QLabel;

namespace ytd {

class HistoryStore;

/// Read-only browser for the persistent download history.
class HistoryDialog : public QDialog {
    Q_OBJECT
public:
    explicit HistoryDialog(HistoryStore* history, QWidget* parent = nullptr);

private:
    void refresh();
    void updateButtons();
    void openSelectedFile();
    void openSelectedFolder();
    void clearHistory();
    int selectedRow() const;

    HistoryStore* m_history = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_openFileButton = nullptr;
    QPushButton* m_openFolderButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QLabel* m_summaryLabel = nullptr;
};

} // namespace ytd
