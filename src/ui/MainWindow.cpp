#include "ytdownloader/ui/MainWindow.h"

#include "ytdownloader/core/DownloadManager.h"
#include "ytdownloader/core/DownloadTask.h"
#include "ytdownloader/core/Formatting.h"
#include "ytdownloader/core/Logging.h"
#include "ytdownloader/core/ToolResolver.h"
#include "ytdownloader/core/UrlValidator.h"
#include "ytdownloader/ui/AddTaskDialog.h"
#include "ytdownloader/ui/DownloadTableModel.h"
#include "ytdownloader/ui/HelpDialog.h"
#include "ytdownloader/ui/HistoryDialog.h"
#include "ytdownloader/ui/IconFactory.h"
#include "ytdownloader/ui/ProgressDelegate.h"
#include "ytdownloader/ui/SettingsDialog.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStorageInfo>
#include <QTableView>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace ytd {
namespace {

const QString kWindowTitle = QStringLiteral("Stream Downloader");

QString sessionPath()
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        directory = QDir(QDir::homePath()).filePath(QStringLiteral(".stream-downloader"));
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("session.json"));
}

QString shortenVersion(QString text)
{
    text = text.simplified();
    if (text.size() > 140)
        text = text.left(137) + QStringLiteral("...");
    return text;
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_history()
    , m_manager(new DownloadManager(this))
{
    setWindowTitle(kWindowTitle);
    setWindowIcon(IconFactory::appIcon());
    setMinimumSize(900, 560);
    resize(1100, 680);
    setAcceptDrops(true);

    m_settings = m_settingsStore.load();
    if (!m_history.load())
        Logging::warning(QStringLiteral("The history could not be loaded."));
    m_manager->setHistoryStore(&m_history);
    m_manager->setMaxConcurrent(m_settings.maxConcurrent);

    createActions();
    createMenus();
    createToolBar();
    createCentralWidget();
    createBottomPanel();
    createConnections();

    applySettings();
    updateRowHeight();

    if (!m_settings.windowGeometry.isEmpty())
        restoreGeometry(m_settings.windowGeometry);

    if (!m_settings.tableHeaderState.isEmpty())
        m_table->horizontalHeader()->restoreState(m_settings.tableHeaderState);

    const int restored = m_manager->loadSessionFromFile(sessionFilePath());
    if (restored > 0) {
        showStatusMessage(tr("%1 interrupted task(s) restored as paused. "
                             "Use Start / Resume to continue.")
                              .arg(restored), 9000);
    } else {
        showStatusMessage(tr("Ready. Add a task with Ctrl+N."), 6000);
    }

    m_statsTimer = new QTimer(this);
    m_statsTimer->setInterval(1000);
    connect(m_statsTimer, &QTimer::timeout, this, &MainWindow::updateStatistics);
    m_statsTimer->start();

    updateStatistics();
    updateActions();

    if (ToolResolver::findYtDlp().isEmpty()) {
        showStatusMessage(tr("yt-dlp is missing: video link analysis "
                             "is unavailable. See Tools > Check Components."),
                          12000);
    }
}

MainWindow::~MainWindow()
{
    if (m_statsTimer)
        m_statsTimer->stop();
}

void MainWindow::createActions()
{
    m_addAction = new QAction(IconFactory::icon(IconFactory::Icon::Add),
                              tr("Add Task…"), this);
    m_addAction->setShortcut(QKeySequence::New);
    m_addAction->setStatusTip(tr("Add a video or live stream to download"));
    connect(m_addAction, &QAction::triggered, this, [this] { addTask(); });

    m_settingsAction = new QAction(IconFactory::icon(IconFactory::Icon::Settings),
                                   tr("Settings…"), this);
    m_settingsAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::openSettings);

    m_quitAction = new QAction(tr("Quit"), this);
    m_quitAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Q")));
    connect(m_quitAction, &QAction::triggered, this, &QWidget::close);

    m_removeAction = new QAction(IconFactory::icon(IconFactory::Icon::Remove),
                                 tr("Remove Task"), this);
    m_removeAction->setShortcut(QKeySequence::Delete);
    connect(m_removeAction, &QAction::triggered, this, &MainWindow::removeSelected);

    m_selectAllAction = new QAction(tr("Select All"), this);
    m_selectAllAction->setShortcut(QKeySequence::SelectAll);
    connect(m_selectAllAction, &QAction::triggered, this, [this] {
        if (m_table)
            m_table->selectAll();
    });

    m_copyUrlAction = new QAction(tr("Copy Address"), this);
    m_copyUrlAction->setShortcut(QKeySequence::Copy);
    connect(m_copyUrlAction, &QAction::triggered, this, &MainWindow::copySelectedUrl);

    m_startAction = new QAction(IconFactory::icon(IconFactory::Icon::Start),
                                tr("Start / Resume"), this);
    m_startAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+R")));
    m_startAction->setStatusTip(tr("Start or resume the selected tasks"));
    connect(m_startAction, &QAction::triggered, this, &MainWindow::startSelected);

    m_pauseAction = new QAction(IconFactory::icon(IconFactory::Icon::Pause),
                                tr("Pause"), this);
    m_pauseAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+P")));
    m_pauseAction->setStatusTip(tr("Pause the selected transfers"));
    connect(m_pauseAction, &QAction::triggered, this, &MainWindow::pauseSelected);

    m_cancelAction = new QAction(IconFactory::icon(IconFactory::Icon::Stop),
                                 tr("Cancel"), this);
    m_cancelAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Del")));
    m_cancelAction->setStatusTip(tr("Stop and cancel the selected transfers"));
    connect(m_cancelAction, &QAction::triggered, this, &MainWindow::cancelSelected);

    m_openFolderAction = new QAction(IconFactory::icon(IconFactory::Icon::Folder),
                                     tr("Open Folder"), this);
    m_openFolderAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    m_openFolderAction->setStatusTip(tr("Show the file in Windows Explorer"));
    connect(m_openFolderAction, &QAction::triggered, this, &MainWindow::openSelectedFolder);

    m_openFileAction = new QAction(IconFactory::icon(IconFactory::Icon::OpenFile),
                                   tr("Open File"), this);
    connect(m_openFileAction, &QAction::triggered, this, &MainWindow::openSelectedFile);

    m_historyAction = new QAction(IconFactory::icon(IconFactory::Icon::History),
                                  tr("History…"), this);
    m_historyAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+H")));
    connect(m_historyAction, &QAction::triggered, this, &MainWindow::showHistory);

    m_errorDetailsAction = new QAction(tr("Show Error Details…"), this);
    connect(m_errorDetailsAction, &QAction::triggered, this, &MainWindow::showErrorDetails);

    m_startAllAction = new QAction(tr("Start All"), this);
    connect(m_startAllAction, &QAction::triggered, this, [this] {
        m_manager->startAll();
        showStatusMessage(tr("Starting queued tasks."));
    });

    m_pauseAllAction = new QAction(tr("Pause All"), this);
    connect(m_pauseAllAction, &QAction::triggered, this, [this] {
        m_manager->pauseAll();
        showStatusMessage(tr("Pausing active downloads."));
    });

    m_removeFinishedAction = new QAction(tr("Remove Finished Tasks"), this);
    connect(m_removeFinishedAction, &QAction::triggered, this, [this] {
        m_manager->removeAllFinished();
        showStatusMessage(tr("Finished tasks were removed from the list."));
    });

    m_viewToolBarAction = new QAction(tr("Toolbar"), this);
    m_viewToolBarAction->setCheckable(true);
    connect(m_viewToolBarAction, &QAction::toggled, this, [this](bool visible) {
        if (m_toolBar)
            m_toolBar->setVisible(visible);
        m_settings.showToolBar = visible;
    });

    m_viewBottomPanelAction = new QAction(tr("Bottom Panel"), this);
    m_viewBottomPanelAction->setCheckable(true);
    connect(m_viewBottomPanelAction, &QAction::toggled, this, [this](bool visible) {
        if (m_bottomPanel)
            m_bottomPanel->setVisible(visible);
        m_settings.showBottomPanel = visible;
    });

    m_refreshAction = new QAction(IconFactory::icon(IconFactory::Icon::Refresh),
                                  tr("Refresh"), this);
    m_refreshAction->setShortcut(QKeySequence::Refresh);
    connect(m_refreshAction, &QAction::triggered, this, [this] {
        updateStatistics();
        updateActions();
        showStatusMessage(tr("View refreshed."), 2500);
    });

    m_checkComponentsAction = new QAction(tr("Check Components…"), this);
    connect(m_checkComponentsAction, &QAction::triggered,
            this, &MainWindow::checkComponents);

    m_openLogsAction = new QAction(tr("Open Log Folder"), this);
    connect(m_openLogsAction, &QAction::triggered, this,
            &MainWindow::openLogDirectory);

    m_helpAction = new QAction(tr("Stream Downloader Help"), this);
    m_helpAction->setShortcut(QKeySequence::HelpContents);
    connect(m_helpAction, &QAction::triggered, this, &MainWindow::showHelp);

    m_aboutAction = new QAction(tr("About Stream Downloader…"), this);
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::showAbout);
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->addAction(m_addAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_settingsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_quitAction);

    QMenu* editMenu = menuBar()->addMenu(tr("&Edit"));
    editMenu->addAction(m_copyUrlAction);
    editMenu->addAction(m_selectAllAction);
    editMenu->addSeparator();
    editMenu->addAction(m_removeAction);

    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->addAction(m_viewToolBarAction);
    viewMenu->addAction(m_viewBottomPanelAction);
    viewMenu->addSeparator();
    viewMenu->addAction(m_refreshAction);

    QMenu* downloadsMenu = menuBar()->addMenu(tr("&Downloads"));
    downloadsMenu->addAction(m_startAction);
    downloadsMenu->addAction(m_pauseAction);
    downloadsMenu->addAction(m_cancelAction);
    downloadsMenu->addSeparator();
    downloadsMenu->addAction(m_startAllAction);
    downloadsMenu->addAction(m_pauseAllAction);
    downloadsMenu->addSeparator();
    downloadsMenu->addAction(m_openFolderAction);
    downloadsMenu->addAction(m_openFileAction);
    downloadsMenu->addAction(m_errorDetailsAction);
    downloadsMenu->addSeparator();
    downloadsMenu->addAction(m_historyAction);
    downloadsMenu->addAction(m_removeFinishedAction);
    downloadsMenu->addSeparator();
    downloadsMenu->addAction(m_removeAction);

    QMenu* toolsMenu = menuBar()->addMenu(tr("&Tools"));
    toolsMenu->addAction(m_checkComponentsAction);
    toolsMenu->addAction(m_openLogsAction);
    toolsMenu->addSeparator();
    toolsMenu->addAction(m_settingsAction);

    QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->addAction(m_helpAction);
    helpMenu->addSeparator();
    helpMenu->addAction(m_aboutAction);
}

void MainWindow::createToolBar()
{
    m_toolBar = addToolBar(tr("Main"));
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setFloatable(false);
    m_toolBar->setIconSize(QSize(24, 24));
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    QFont toolbarFont = m_toolBar->font();
    toolbarFont.setPointSizeF(8.5);
    m_toolBar->setFont(toolbarFont);

    m_toolBar->addAction(m_addAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_startAction);
    m_toolBar->addAction(m_pauseAction);
    m_toolBar->addAction(m_cancelAction);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_openFolderAction);
}

void MainWindow::createCentralWidget()
{
    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_table = new QTableView(central);
    m_table->setObjectName(QStringLiteral("downloadTable"));
    m_model = new DownloadTableModel(m_manager, m_table);
    m_progressDelegate = new ProgressDelegate(m_table);
    m_table->setModel(m_model);
    m_table->setItemDelegateForColumn(DownloadTableModel::ProgressColumn, m_progressDelegate);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setSortingEnabled(false);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(26);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->setColumnWidth(DownloadTableModel::FormatColumn, 72);
    m_table->setColumnWidth(DownloadTableModel::QualityColumn, 160);
    m_table->setColumnWidth(DownloadTableModel::SizeColumn, 95);
    m_table->setColumnWidth(DownloadTableModel::ProgressColumn, 160);
    m_table->setColumnWidth(DownloadTableModel::SpeedColumn, 100);
    m_table->setColumnWidth(DownloadTableModel::StateColumn, 115);
    m_table->horizontalHeader()->setSectionResizeMode(
        DownloadTableModel::NameColumn, QHeaderView::Stretch);
    for (int column = DownloadTableModel::FormatColumn;
         column <= DownloadTableModel::StateColumn; ++column) {
        m_table->horizontalHeader()->setSectionResizeMode(
            column, QHeaderView::Interactive);
    }

    layout->addWidget(m_table, 1);
    setCentralWidget(central);
}

void MainWindow::createBottomPanel()
{
    auto* central = centralWidget();
    auto* layout = qobject_cast<QVBoxLayout*>(central->layout());
    if (!layout)
        return;

    m_bottomPanel = new QFrame(central);
    m_bottomPanel->setObjectName(QStringLiteral("bottomPanel"));
    m_bottomPanel->setFrameShape(QFrame::NoFrame);
    auto* panelLayout = new QHBoxLayout(m_bottomPanel);
    panelLayout->setContentsMargins(10, 6, 10, 6);
    panelLayout->setSpacing(10);

    auto makeSep = [this] {
        auto* line = new QFrame(m_bottomPanel);
        line->setFrameShape(QFrame::VLine);
        line->setFrameShadow(QFrame::Sunken);
        return line;
    };

    m_activeLabel = new QLabel(tr("Active: 0"), m_bottomPanel);
    m_activeLabel->setObjectName(QStringLiteral("metricLabel"));
    m_completedLabel = new QLabel(tr("Completed: 0"), m_bottomPanel);
    m_completedLabel->setObjectName(QStringLiteral("metricLabel"));
    m_speedLabel = new QLabel(tr("Total speed: 0 B/s"), m_bottomPanel);
    m_speedLabel->setObjectName(QStringLiteral("metricLabel"));
    m_diskLabel = new QLabel(tr("Disk space: —"), m_bottomPanel);
    m_diskLabel->setObjectName(QStringLiteral("metricLabel"));

    panelLayout->addWidget(m_activeLabel);
    panelLayout->addWidget(makeSep());
    panelLayout->addWidget(m_completedLabel);
    panelLayout->addWidget(makeSep());
    panelLayout->addWidget(m_speedLabel);
    panelLayout->addStretch(1);
    panelLayout->addWidget(m_diskLabel);

    layout->addWidget(m_bottomPanel);

    statusBar()->setSizeGripEnabled(true);
    auto* versionLabel = new QLabel(QStringLiteral("Version %1")
                                        .arg(QStringLiteral(YTD_VERSION)), this);
    versionLabel->setObjectName(QStringLiteral("metricLabel"));
    versionLabel->setStyleSheet(QStringLiteral("color: #6a6a6a;"));
    statusBar()->addPermanentWidget(versionLabel);
    statusBar()->showMessage(tr("Ready."));
}

void MainWindow::createConnections()
{
    connect(m_manager, &DownloadManager::statsChanged,
            this, &MainWindow::updateStatistics);
    connect(m_manager, &DownloadManager::statsChanged,
            this, &MainWindow::updateActions);
    connect(m_manager, &DownloadManager::taskCompleted,
            this, &MainWindow::handleTaskCompleted);
    connect(m_manager, &DownloadManager::taskFailed,
            this, &MainWindow::handleTaskFailed);
    connect(m_manager, &DownloadManager::message, this, [this](const QString& message) {
        showStatusMessage(message, 8000);
    });

    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::updateActions);

    connect(m_table, &QTableView::customContextMenuRequested, this,
            [this](const QPoint& position) {
        if (!m_table)
            return;
        const QModelIndex index = m_table->indexAt(position);
        if (index.isValid()) {
            const QModelIndexList selectedRows =
                m_table->selectionModel()->selectedRows();
            bool alreadySelected = false;
            for (const QModelIndex& row : selectedRows) {
                if (row.row() == index.row()) {
                    alreadySelected = true;
                    break;
                }
            }
            if (!alreadySelected) {
                m_table->selectionModel()->select(
                    index, QItemSelectionModel::ClearAndSelect
                               | QItemSelectionModel::Rows);
            }
        }

        QMenu menu(this);
        menu.addAction(m_startAction);
        menu.addAction(m_pauseAction);
        menu.addAction(m_cancelAction);
        menu.addSeparator();
        menu.addAction(m_openFolderAction);
        menu.addAction(m_openFileAction);
        menu.addAction(m_copyUrlAction);
        if (m_errorDetailsAction->isEnabled())
            menu.addAction(m_errorDetailsAction);
        menu.addSeparator();
        menu.addAction(m_removeAction);
        menu.exec(m_table->viewport()->mapToGlobal(position));
    });

    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex& index) {
        if (!index.isValid())
            return;
        DownloadTask* task = m_manager->taskAt(index.row());
        if (task && task->state == TaskState::Completed
            && !task->filePath.isEmpty()) {
            openSelectedFile();
        }
    });

    connect(m_manager, &DownloadManager::taskAdded, this, [this](const QUuid& id) {
        updateActions();
        Q_UNUSED(id);
    });
    connect(m_manager, &DownloadManager::taskRemoved, this, [this](const QUuid&) {
        updateActions();
    });
}

void MainWindow::applySettings()
{
    m_manager->setMaxConcurrent(m_settings.maxConcurrent);

    if (m_toolBar) {
        QSignalBlocker blocker(m_viewToolBarAction);
        m_viewToolBarAction->setChecked(m_settings.showToolBar);
        m_toolBar->setVisible(m_settings.showToolBar);
    }
    if (m_bottomPanel) {
        QSignalBlocker blocker(m_viewBottomPanelAction);
        m_viewBottomPanelAction->setChecked(m_settings.showBottomPanel);
        m_bottomPanel->setVisible(m_settings.showBottomPanel);
    }
    updateRowHeight();
    updateStatistics();
}

void MainWindow::persistSettings()
{
    saveWindowState();
    if (!m_settingsStore.save(m_settings))
        showStatusMessage(tr("Settings could not be saved."), 8000);
}

void MainWindow::saveWindowState()
{
    m_settings.windowGeometry = saveGeometry();
    if (m_table && m_table->horizontalHeader())
        m_settings.tableHeaderState = m_table->horizontalHeader()->saveState();
}

void MainWindow::openSettings()
{
    SettingsDialog dialog(m_settings, this);
    connect(&dialog, &SettingsDialog::applied, this,
            [this](const SettingsData& settingsData) {
        m_settings = settingsData;
        applySettings();
        persistSettings();
        showStatusMessage(tr("Settings applied."), 3000);
    });
    if (dialog.exec() == QDialog::Accepted) {
        m_settings = dialog.result();
        applySettings();
        persistSettings();
        showStatusMessage(tr("Settings saved."), 4000);
    }
}

void MainWindow::addTask(const QString& initialUrl)
{
    AddTaskDialog dialog(m_settings, this);
    if (!initialUrl.isEmpty())
        dialog.setUrl(initialUrl);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const DownloadRequest request = dialog.request();
    DownloadTask* task = m_manager->addTask(request);
    if (!task) {
        QMessageBox::warning(this, tr("Cannot Add Task"),
                             tr("The task could not be added. "
                                "Check the address and destination folder."));
        return;
    }
    selectTask(task->id);
    showStatusMessage(tr("Task added: %1").arg(task->displayName()), 5000);
}

void MainWindow::showHistory()
{
    HistoryDialog dialog(&m_history, this);
    dialog.exec();
    updateStatistics();
}

void MainWindow::showHelp()
{
    HelpDialog dialog(this);
    dialog.exec();
}

void MainWindow::showAbout()
{
    QMessageBox box(this);
    box.setWindowTitle(tr("About Stream Downloader"));
    box.setIcon(QMessageBox::Information);
    box.setTextFormat(Qt::RichText);
    box.setText(tr(
        "<h3>Stream Downloader %1</h3>"
        "<p>Windows download manager for video and live streams you own or are "
        "authorized to download.</p>"
        "<p>Supported sources include YouTube, Twitch, Kick and other sites "
        "handled by yt-dlp.</p>"
        "<p>Built in C++ with Qt %2 and compiled with MSVC.</p>"
        "<p><b>Stream Downloader does not bypass DRM protection or access "
        "restrictions.</b></p>"
        "<p>Download engine: yt-dlp (Unlicense).<br>"
        "Merging and conversion: ffmpeg (GPL).<br>"
        "Framework: Qt %2 (LGPL v3).</p>"
        "<p>Proprietary software — all rights reserved.</p>")
             .arg(QStringLiteral(YTD_VERSION), QString::fromLatin1(qVersion())));
    box.setInformativeText(tr("Settings and history are stored in:\n%1")
                               .arg(QDir::toNativeSeparators(
                                   QStandardPaths::writableLocation(
                                       QStandardPaths::AppDataLocation))));
    box.exec();
}

void MainWindow::checkComponents()
{
    const ToolStatus ytdlp = ToolResolver::queryYtDlp();
    const ToolStatus ffmpeg = ToolResolver::queryFfmpeg();
    const ToolStatus ffprobe = ToolResolver::queryFfprobe();

    auto componentText = [](const ToolStatus& status, const QString& name) {
        if (status.available() && status.error.isEmpty()) {
            return tr("<b>%1:</b> available<br>%2<br><span style='color:#555;'>%3</span>")
                .arg(name,
                     shortenVersion(status.version.isEmpty()
                                        ? tr("Unknown version") : status.version),
                     QDir::toNativeSeparators(status.path));
        }
        return tr("<b>%1:</b> <span style='color:#9a322d;'>unavailable</span><br>%2")
            .arg(name,
                 status.error.isEmpty() ? tr("Component not found.") : status.error);
    };

    QMessageBox box(this);
    box.setWindowTitle(tr("Check Components"));
    box.setIcon(ytdlp.available() ? QMessageBox::Information : QMessageBox::Warning);
    box.setTextFormat(Qt::RichText);
    box.setText(tr("<h3>Runtime Components</h3>"
                   "<p>%1</p><p>%2</p><p>%3</p>"
                   "<p style='color:#555;'>Application folder:<br>%4<br><br>"
                   "Log:<br>%5</p>")
                    .arg(componentText(ytdlp, QStringLiteral("yt-dlp")),
                         componentText(ffmpeg, QStringLiteral("ffmpeg")),
                         componentText(ffprobe, QStringLiteral("ffprobe")),
                         QDir::toNativeSeparators(ToolResolver::applicationDirectory()),
                         QDir::toNativeSeparators(Logging::defaultLogPath())));
    if (!ytdlp.available() || !ffmpeg.available()) {
        box.setInformativeText(tr(
            "Missing components can be installed by running "
            "scripts\\fetch-tools.ps1 from the application folder, "
            "or by reinstalling Stream Downloader.\n\n"
            "ffmpeg is required to merge video and audio and to "
            "convert audio tracks."));
    }
    box.exec();
}

void MainWindow::openLogDirectory()
{
    const QString directory = Logging::logDirectory();
    QDir().mkpath(directory);
    QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
}

QList<QUuid> MainWindow::selectedIds() const
{
    QList<QUuid> ids;
    if (!m_table || !m_table->selectionModel())
        return ids;
    const QModelIndexList rows = m_table->selectionModel()->selectedRows();
    for (const QModelIndex& index : rows) {
        if (!index.isValid())
            continue;
        const QUuid id = index.data(DownloadTableModel::IdRole).toUuid();
        if (!id.isNull() && !ids.contains(id))
            ids.append(id);
    }
    return ids;
}

DownloadTask* MainWindow::selectedTask() const
{
    const QList<QUuid> ids = selectedIds();
    if (ids.isEmpty())
        return nullptr;
    return m_manager->task(ids.first());
}

void MainWindow::startSelected()
{
    const QList<QUuid> ids = selectedIds();
    for (const QUuid& id : ids)
        m_manager->startTask(id);
    if (!ids.isEmpty())
        showStatusMessage(tr("Starting %1 task(s).").arg(ids.size()));
}

void MainWindow::pauseSelected()
{
    const QList<QUuid> ids = selectedIds();
    for (const QUuid& id : ids)
        m_manager->pauseTask(id);
    if (!ids.isEmpty())
        showStatusMessage(tr("Pausing %1 task(s).").arg(ids.size()));
}

void MainWindow::cancelSelected()
{
    const QList<QUuid> ids = selectedIds();
    if (ids.isEmpty())
        return;

    bool hasActiveLive = false;
    for (const QUuid& id : ids) {
        if (DownloadTask* task = m_manager->task(id)) {
            if (task->isLive && task->isActive())
                hasActiveLive = true;
        }
    }
    if (hasActiveLive) {
        const auto answer = QMessageBox::question(
            this, tr("Stop Live Recording"),
            tr("Stopping a live recording deletes the captured temporary data. "
               "Continue?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes)
            return;
    }

    for (const QUuid& id : ids)
        m_manager->cancelTask(id);
    if (!ids.isEmpty())
        showStatusMessage(tr("Canceling %1 task(s).").arg(ids.size()));
}

void MainWindow::removeSelected()
{
    const QList<QUuid> ids = selectedIds();
    if (ids.isEmpty())
        return;

    bool hasActive = false;
    for (const QUuid& id : ids) {
        if (DownloadTask* task = m_manager->task(id)) {
            if (task->isActive())
                hasActive = true;
        }
    }

    if (m_settings.confirmBeforeRemove) {
        QMessageBox box(this);
        box.setWindowTitle(tr("Remove Tasks"));
        box.setIcon(QMessageBox::Question);
        box.setText(tr("Remove %1 task(s) from the list?").arg(ids.size()));
        QString details = tr("Files that have already been downloaded will not be deleted.");
        if (hasActive) {
            details = tr("Active transfers will be canceled and their temporary "
                         "files deleted. Files that have already been downloaded "
                         "will not be deleted.");
        }
        box.setInformativeText(details);
        box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        box.setDefaultButton(QMessageBox::No);
        box.button(QMessageBox::Yes)->setText(tr("Yes"));
        box.button(QMessageBox::No)->setText(tr("No"));
        if (box.exec() != QMessageBox::Yes)
            return;
    }

    for (const QUuid& id : ids)
        m_manager->removeTask(id);
    showStatusMessage(tr("%1 task(s) removed.").arg(ids.size()));
}

void MainWindow::openSelectedFolder()
{
    DownloadTask* task = selectedTask();
    if (!task) {
        const QString directory = m_settings.downloadDirectory;
        if (UrlValidator::ensureWritableDirectory(directory))
            QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
        return;
    }
    openFolderForTask(task);
}

void MainWindow::openFolderForTask(const DownloadTask* task)
{
    if (!task)
        return;

    if (!task->filePath.isEmpty() && QFileInfo::exists(task->filePath)) {
        const QString nativePath = QDir::toNativeSeparators(task->filePath);
        const bool started = QProcess::startDetached(
            QStringLiteral("explorer.exe"),
            QStringList{ QStringLiteral("/select,") + nativePath });
        if (started)
            return;
    }

    const QString directory = task->targetDirectory;
    if (!directory.isEmpty() && QFileInfo(directory).isDir()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(directory));
        return;
    }

    const QString fallback = m_settings.downloadDirectory;
    if (UrlValidator::ensureWritableDirectory(fallback))
        QDesktopServices::openUrl(QUrl::fromLocalFile(fallback));
}

void MainWindow::openSelectedFile()
{
    DownloadTask* task = selectedTask();
    if (!task || task->filePath.isEmpty())
        return;
    if (!QFileInfo::exists(task->filePath)) {
        QMessageBox::information(this, tr("File Not Found"),
                                 tr("The file no longer exists at this location:\n%1")
                                     .arg(QDir::toNativeSeparators(task->filePath)));
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(task->filePath));
}

void MainWindow::copySelectedUrl()
{
    const QList<QUuid> ids = selectedIds();
    if (ids.isEmpty())
        return;
    QStringList urls;
    for (const QUuid& id : ids) {
        if (DownloadTask* task = m_manager->task(id))
            urls << task->url;
    }
    if (!urls.isEmpty()) {
        QApplication::clipboard()->setText(urls.join(QLatin1Char('\n')));
        showStatusMessage(tr("Address copied to the clipboard."), 3000);
    }
}

void MainWindow::showErrorDetails()
{
    DownloadTask* task = selectedTask();
    if (!task || task->state != TaskState::Failed)
        return;

    QMessageBox box(this);
    box.setWindowTitle(tr("Error Details"));
    box.setIcon(QMessageBox::Warning);
    box.setText(tr("The download for %1 failed.").arg(task->displayName()));
    box.setInformativeText(task->errorMessage.isEmpty()
                               ? tr("No additional details are available.")
                               : task->errorMessage);
    box.setDetailedText(tr("Address:\n%1\n\nDestination folder:\n%2\n\n"
                           "Also check the log folder "
                           "(Tools > Open Log Folder).")
                            .arg(task->url,
                                 QDir::toNativeSeparators(task->targetDirectory)));
    box.exec();
}

void MainWindow::updateActions()
{
    if (!m_table || !m_table->selectionModel())
        return;

    const QList<QUuid> ids = selectedIds();
    bool canStart = false;
    bool canPause = false;
    bool canCancel = false;
    bool canOpenFile = false;
    bool canShowError = false;
    for (const QUuid& id : ids) {
        DownloadTask* task = m_manager->task(id);
        if (!task)
            continue;
        canStart = canStart || task->canStart();
        canPause = canPause || task->canPause();
        canCancel = canCancel || task->canCancel();
        canOpenFile = canOpenFile
            || (task->state == TaskState::Completed
                && !task->filePath.isEmpty()
                && QFileInfo::exists(task->filePath));
        canShowError = canShowError || task->state == TaskState::Failed;
    }

    m_startAction->setEnabled(canStart);
    m_pauseAction->setEnabled(canPause);
    m_cancelAction->setEnabled(canCancel);
    m_openFileAction->setEnabled(canOpenFile);
    m_copyUrlAction->setEnabled(!ids.isEmpty());
    m_removeAction->setEnabled(!ids.isEmpty());
    m_errorDetailsAction->setEnabled(canShowError);
    m_openFolderAction->setEnabled(true);

    bool anyStartable = false;
    bool anyPausable = false;
    bool anyFinished = false;
    for (DownloadTask* task : m_manager->tasks()) {
        anyStartable = anyStartable || task->canStart();
        anyPausable = anyPausable || task->canPause()
            || task->state == TaskState::Queued;
        anyFinished = anyFinished || task->state == TaskState::Completed
            || task->state == TaskState::Failed
            || task->state == TaskState::Canceled;
    }
    m_startAllAction->setEnabled(anyStartable);
    m_pauseAllAction->setEnabled(anyPausable);
    m_removeFinishedAction->setEnabled(anyFinished);
}

void MainWindow::updateStatistics()
{
    if (!m_manager)
        return;

    const int active = m_manager->activeCount();
    const int completed = m_manager->completedCount();
    const double speed = m_manager->totalSpeed();

    m_activeLabel->setText(tr("Active: %1").arg(active));
    m_activeLabel->setToolTip(tr("%1 queued task(s)").arg(m_manager->queuedCount()));
    m_completedLabel->setText(tr("Completed: %1").arg(completed));
    m_speedLabel->setText(tr("Total speed: %1").arg(Formatting::speed(speed)));

    const QStorageInfo storage(m_settings.downloadDirectory);
    if (storage.isValid() && storage.isReady()) {
        m_diskLabel->setText(tr("Disk space: %1 free")
                                 .arg(Formatting::bytes(storage.bytesAvailable())));
    } else {
        m_diskLabel->setText(tr("Disk space: —"));
    }

    if (active > 0) {
        setWindowTitle(tr("%1 - %2 download(s) in progress")
                           .arg(kWindowTitle)
                           .arg(active));
    } else {
        setWindowTitle(kWindowTitle);
    }
}

void MainWindow::updateRowHeight()
{
    if (!m_table)
        return;
    const int height = m_settings.compactRows ? 22 : 26;
    m_table->verticalHeader()->setDefaultSectionSize(height);
    for (int row = 0; row < m_model->rowCount(); ++row)
        m_table->setRowHeight(row, height);
}

void MainWindow::selectTask(const QUuid& id)
{
    const int row = m_manager->rowOf(id);
    if (row < 0 || !m_table)
        return;
    const QModelIndex index = m_model->index(row, DownloadTableModel::NameColumn);
    m_table->selectionModel()->select(
        index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    m_table->scrollTo(index, QAbstractItemView::EnsureVisible);
}

void MainWindow::showStatusMessage(const QString& message, int timeoutMs)
{
    statusBar()->showMessage(message, timeoutMs);
}

void MainWindow::handleTaskCompleted(const QUuid& id, const QString& filePath)
{
    DownloadTask* task = m_manager->task(id);
    const QString name = task ? task->displayName()
                              : QFileInfo(filePath).fileName();
    showStatusMessage((task && task->isLive)
                          ? tr("Live recording completed: %1").arg(name)
                          : tr("Download completed: %1").arg(name),
                      8000);
    updateStatistics();
    updateActions();
    if (m_settings.openFolderAfterDownload)
        maybeRevealFile(filePath);
}

void MainWindow::handleTaskFailed(const QUuid& id, const QString& message)
{
    DownloadTask* task = m_manager->task(id);
    const QString name = task ? task->displayName() : QStringLiteral("task");
    showStatusMessage(tr("Download failed: %1 - %2").arg(name, message), 10000);
    updateStatistics();
    updateActions();
}

void MainWindow::maybeRevealFile(const QString& filePath)
{
    if (filePath.isEmpty() || !QFileInfo::exists(filePath))
        return;
    QTimer::singleShot(300, this, [filePath] {
        const QString nativePath = QDir::toNativeSeparators(filePath);
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                QStringList{ QStringLiteral("/select,") + nativePath });
    });
}

QString MainWindow::sessionFilePath() const
{
    return sessionPath();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (m_manager->activeCount() > 0) {
        QMessageBox box(this);
        box.setWindowTitle(tr("Quit Stream Downloader"));
        box.setIcon(QMessageBox::Question);
        box.setText(tr("Downloads are in progress."));
        box.setInformativeText(
            tr("Do you want to quit now?\n\n"
               "Transfers will be interrupted. Tasks will be restored as paused "
               "on the next start and can be resumed."));
        box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        box.setDefaultButton(QMessageBox::No);
        box.button(QMessageBox::Yes)->setText(tr("Quit"));
        box.button(QMessageBox::No)->setText(tr("Cancel"));
        if (box.exec() != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }

    saveWindowState();
    m_manager->prepareForShutdown();
    if (!m_manager->saveSessionToFile(sessionFilePath()))
        Logging::warning(QStringLiteral("The session could not be saved."));

    m_settingsStore.save(m_settings);
    Logging::info(QStringLiteral("Closing Stream Downloader."));
    event->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    const QMimeData* mime = event->mimeData();
    if (mime->hasUrls() || UrlValidator::isValidHttpUrl(mime->text()))
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event)
{
    const QMimeData* mime = event->mimeData();
    QString url;
    if (mime->hasUrls() && !mime->urls().isEmpty())
        url = mime->urls().first().toString();
    if (url.isEmpty())
        url = mime->text().trimmed();

    if (UrlValidator::isValidHttpUrl(url)) {
        event->acceptProposedAction();
        addTask(UrlValidator::normalized(url));
    }
}

} // namespace ytd
