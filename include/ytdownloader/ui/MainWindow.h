#pragma once

#include "ytdownloader/core/HistoryStore.h"
#include "ytdownloader/core/Settings.h"

#include <QMainWindow>
#include <QList>
#include <QUuid>

class QAction;
class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QFrame;
class QLabel;
class QTableView;
class QTimer;
class QToolBar;

namespace ytd {

class DownloadManager;
class DownloadTableModel;
class DownloadTask;
class ProgressDelegate;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createCentralWidget();
    void createBottomPanel();
    void createConnections();
    void applySettings();
    void persistSettings();

    void addTask(const QString& initialUrl = QString());
    void openSettings();
    void showHistory();
    void showHelp();
    void showAbout();
    void checkComponents();
    void openLogDirectory();
    void showErrorDetails();

    void startSelected();
    void pauseSelected();
    void cancelSelected();
    void removeSelected();
    void openSelectedFolder();
    void openFolderForTask(const DownloadTask* task);
    void openSelectedFile();
    void copySelectedUrl();
    void updateActions();
    void updateStatistics();
    void updateRowHeight();
    void selectTask(const QUuid& id);
    QList<QUuid> selectedIds() const;
    DownloadTask* selectedTask() const;

    void showStatusMessage(const QString& message, int timeoutMs = 5000);
    void handleTaskCompleted(const QUuid& id, const QString& filePath);
    void handleTaskFailed(const QUuid& id, const QString& message);
    void maybeRevealFile(const QString& filePath);
    QString sessionFilePath() const;
    void saveWindowState();

    Settings m_settingsStore;
    SettingsData m_settings;
    HistoryStore m_history;
    DownloadManager* m_manager = nullptr;
    DownloadTableModel* m_model = nullptr;
    ProgressDelegate* m_progressDelegate = nullptr;
    QTableView* m_table = nullptr;
    QToolBar* m_toolBar = nullptr;
    QFrame* m_bottomPanel = nullptr;
    QLabel* m_activeLabel = nullptr;
    QLabel* m_completedLabel = nullptr;
    QLabel* m_speedLabel = nullptr;
    QLabel* m_diskLabel = nullptr;
    QTimer* m_statsTimer = nullptr;

    QAction* m_addAction = nullptr;
    QAction* m_settingsAction = nullptr;
    QAction* m_quitAction = nullptr;
    QAction* m_removeAction = nullptr;
    QAction* m_selectAllAction = nullptr;
    QAction* m_copyUrlAction = nullptr;
    QAction* m_errorDetailsAction = nullptr;
    QAction* m_startAction = nullptr;
    QAction* m_pauseAction = nullptr;
    QAction* m_cancelAction = nullptr;
    QAction* m_openFolderAction = nullptr;
    QAction* m_openFileAction = nullptr;
    QAction* m_historyAction = nullptr;
    QAction* m_startAllAction = nullptr;
    QAction* m_pauseAllAction = nullptr;
    QAction* m_removeFinishedAction = nullptr;
    QAction* m_viewToolBarAction = nullptr;
    QAction* m_viewBottomPanelAction = nullptr;
    QAction* m_refreshAction = nullptr;
    QAction* m_checkComponentsAction = nullptr;
    QAction* m_openLogsAction = nullptr;
    QAction* m_helpAction = nullptr;
    QAction* m_aboutAction = nullptr;
};

} // namespace ytd
