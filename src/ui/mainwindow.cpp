#include "mainwindow.h"
#include "editor.h"
#include "editorwidget.h"
#include "editormanager.h"
#include "projectmanager.h"
#include "project.h"
#include "buildmanager.h"
#include "projectexplorer.h"
#include "outputconsole.h"
#include "problemspanel.h"
#include "welcomeview.h"
#include "settingsdialog.h"
#include "aboutdialog.h"
#include "config.h"
#include "paths.h"
#include "logger.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QCloseEvent>
#include <QVBoxLayout>
#include <QSplitter>
#include <QToolButton>
#include <QMenu>
#include <QDesktopServices>
#include <QUrl>

namespace picolab {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle("PicoLab");
    setMinimumSize(1200, 800);

    // Initialize managers
    m_editorManager = std::make_unique<EditorManager>(this);
    m_projectManager = std::make_unique<ProjectManager>(this);
    m_buildManager = std::make_unique<BuildManager>(this);

    setupActions();
    setupMenus();
    setupToolbars();
    setupDockWidgets();
    setupStatusBar();
    setupConnections();
    restoreSettings();

    // Apply initial settings
    applySettingsToUI();

    LOG_INFO("MainWindow initialized");
}

MainWindow::~MainWindow() {
    saveSettings();
    LOG_INFO("MainWindow destroyed");
}

void MainWindow::initialize() {
    // Initialize paths
    Paths::initialize();

    // Initialize config
    Config::initialize("PicoLab", "PicoLab");

    // Show welcome view if no project
    if (!m_projectManager->hasProject()) {
        toggleWelcomeView(true);
    }

    // Update recent projects menu
    updateRecentProjectsMenu();
}

EditorManager* MainWindow::editorManager() const {
    return m_editorManager.get();
}

ProjectManager* MainWindow::projectManager() const {
    return m_projectManager.get();
}

BuildManager* MainWindow::buildManager() const {
    return m_buildManager.get();
}

ProjectExplorer* MainWindow::projectExplorer() const {
    return m_projectExplorer;
}

OutputConsole* MainWindow::outputConsole() const {
    return m_outputConsole;
}

ProblemsPanel* MainWindow::problemsPanel() const {
    return m_problemsPanel;
}

void MainWindow::setupActions() {
    // File actions
    m_actions.newProject = new QAction(QIcon::fromTheme("document-new"), "New Project...", this);
    m_actions.newProject->setShortcut(QKeySequence::New);
    m_actions.newProject->setStatusTip("Create a new PicoLab project");
    connect(m_actions.newProject, &QAction::triggered, this, &MainWindow::newProject);

    m_actions.openProject = new QAction(QIcon::fromTheme("document-open"), "Open Project...", this);
    m_actions.openProject->setShortcut(QKeySequence::Open);
    m_actions.openProject->setStatusTip("Open an existing project");
    connect(m_actions.openProject, &QAction::triggered, this, &MainWindow::openProject);

    m_actions.saveProject = new QAction(QIcon::fromTheme("document-save"), "Save Project", this);
    m_actions.saveProject->setShortcut(QKeySequence::Save);
    m_actions.saveProject->setStatusTip("Save the current project");
    connect(m_actions.saveProject, &QAction::triggered, this, &MainWindow::saveProject);

    m_actions.closeProject = new QAction("Close Project", this);
    m_actions.closeProject->setStatusTip("Close the current project");
    connect(m_actions.closeProject, &QAction::triggered, this, &MainWindow::closeProject);

    m_actions.newFile = new QAction(QIcon::fromTheme("document-new"), "New File", this);
    m_actions.newFile->setShortcut(QKeySequence::New);
    m_actions.newFile->setStatusTip("Create a new file");
    connect(m_actions.newFile, &QAction::triggered, this, &MainWindow::newFile);

    m_actions.openFile = new QAction(QIcon::fromTheme("document-open"), "Open File...", this);
    m_actions.openFile->setShortcut(QKeySequence::Open);
    m_actions.openFile->setStatusTip("Open an existing file");
    connect(m_actions.openFile, &QAction::triggered, this, &MainWindow::openFile);

    m_actions.saveFile = new QAction(QIcon::fromTheme("document-save"), "Save", this);
    m_actions.saveFile->setShortcut(QKeySequence::Save);
    m_actions.saveFile->setStatusTip("Save the current file");
    connect(m_actions.saveFile, &QAction::triggered, this, &MainWindow::saveFile);

    m_actions.saveFileAs = new QAction("Save As...", this);
    m_actions.saveFileAs->setShortcut(QKeySequence::SaveAs);
    m_actions.saveFileAs->setStatusTip("Save the current file with a new name");
    connect(m_actions.saveFileAs, &QAction::triggered, this, &MainWindow::saveFileAs);

    m_actions.closeFile = new QAction("Close File", this);
    m_actions.closeFile->setShortcut(QKeySequence::Close);
    m_actions.closeFile->setStatusTip("Close the current file");
    connect(m_actions.closeFile, &QAction::triggered, this, &MainWindow::closeFile);

    m_actions.exit = new QAction("Exit", this);
    m_actions.exit->setShortcut(QKeySequence::Quit);
    m_actions.exit->setStatusTip("Exit the application");
    connect(m_actions.exit, &QAction::triggered, this, &QWidget::close);

    // Edit actions
    m_actions.undo = new QAction(QIcon::fromTheme("edit-undo"), "Undo", this);
    m_actions.undo->setShortcut(QKeySequence::Undo);
    connect(m_actions.undo, &QAction::triggered, this, &MainWindow::undo);

    m_actions.redo = new QAction(QIcon::fromTheme("edit-redo"), "Redo", this);
    m_actions.redo->setShortcut(QKeySequence::Redo);
    connect(m_actions.redo, &QAction::triggered, this, &MainWindow::redo);

    m_actions.cut = new QAction(QIcon::fromTheme("edit-cut"), "Cut", this);
    m_actions.cut->setShortcut(QKeySequence::Cut);
    connect(m_actions.cut, &QAction::triggered, this, &MainWindow::cut);

    m_actions.copy = new QAction(QIcon::fromTheme("edit-copy"), "Copy", this);
    m_actions.copy->setShortcut(QKeySequence::Copy);
    connect(m_actions.copy, &QAction::triggered, this, &MainWindow::copy);

    m_actions.paste = new QAction(QIcon::fromTheme("edit-paste"), "Paste", this);
    m_actions.paste->setShortcut(QKeySequence::Paste);
    connect(m_actions.paste, &QAction::triggered, this, &MainWindow::paste);

    m_actions.find = new QAction(QIcon::fromTheme("edit-find"), "Find...", this);
    m_actions.find->setShortcut(QKeySequence::Find);
    connect(m_actions.find, &QAction::triggered, this, &MainWindow::find);

    m_actions.replace = new QAction("Replace...", this);
    m_actions.replace->setShortcut(QKeySequence::Replace);
    connect(m_actions.replace, &QAction::triggered, this, &MainWindow::replace);

    // Build actions
    m_actions.configure = new QAction(QIcon::fromTheme("configure"), "Configure", this);
    m_actions.configure->setStatusTip("Configure the project (run CMake)");
    connect(m_actions.configure, &QAction::triggered, this, &MainWindow::configureProject);

    m_actions.build = new QAction(QIcon::fromTheme("system-run"), "Build", this);
    m_actions.build->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_B));
    m_actions.build->setStatusTip("Build the project");
    connect(m_actions.build, &QAction::triggered, this, &MainWindow::buildProject);

    m_actions.clean = new QAction(QIcon::fromTheme("edit-clear"), "Clean", this);
    m_actions.clean->setStatusTip("Clean the build directory");
    connect(m_actions.clean, &QAction::triggered, this, &MainWindow::cleanProject);

    m_actions.rebuild = new QAction("Rebuild", this);
    m_actions.rebuild->setShortcut(QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_B));
    m_actions.rebuild->setStatusTip("Clean and rebuild the project");
    connect(m_actions.rebuild, &QAction::triggered, this, &MainWindow::rebuildProject);

    m_actions.cancelBuild = new QAction(QIcon::fromTheme("process-stop"), "Cancel Build", this);
    m_actions.cancelBuild->setStatusTip("Cancel the current build");
    connect(m_actions.cancelBuild, &QAction::triggered, this, &MainWindow::cancelBuild);

    // Flash/Upload actions
    m_actions.flashUf2 = new QAction(QIcon::fromTheme("drive-removable-media"), "Flash (UF2 Drag & Drop)", this);
    m_actions.flashUf2->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_F));
    m_actions.flashUf2->setStatusTip("Flash firmware via UF2 drag-and-drop (hold BOOTSEL)");
    connect(m_actions.flashUf2, &QAction::triggered, this, &MainWindow::flashUf2);

    m_actions.flashPicotool = new QAction(QIcon::fromTheme("system-run"), "Flash (picotool)", this);
    m_actions.flashPicotool->setShortcut(QKeySequence(Qt::ControlModifier | Qt::ShiftModifier | Qt::Key_F));
    m_actions.flashPicotool->setStatusTip("Flash firmware via picotool (USB)");
    connect(m_actions.flashPicotool, &QAction::triggered, this, &MainWindow::flashPicotool);

    m_actions.verifyFlash = new QAction(QIcon::fromTheme("dialog-password"), "Verify Flash", this);
    m_actions.verifyFlash->setStatusTip("Verify firmware on device matches ELF");
    connect(m_actions.verifyFlash, &QAction::triggered, this, &MainWindow::verifyFlash);

    m_actions.listDevices = new QAction(QIcon::fromTheme("network-server"), "List Devices", this);
    m_actions.listDevices->setStatusTip("List connected Pico devices");
    connect(m_actions.listDevices, &QAction::triggered, this, &MainWindow::listDevices);

    // View actions
    m_actions.showProjectExplorer = new QAction("Project Explorer", this);
    m_actions.showProjectExplorer->setCheckable(true);
    m_actions.showProjectExplorer->setChecked(true);
    connect(m_actions.showProjectExplorer, &QAction::toggled, this, &MainWindow::toggleProjectExplorer);

    m_actions.showOutputConsole = new QAction("Output Console", this);
    m_actions.showOutputConsole->setCheckable(true);
    m_actions.showOutputConsole->setChecked(true);
    connect(m_actions.showOutputConsole, &QAction::toggled, this, &MainWindow::toggleOutputConsole);

    m_actions.showProblemsPanel = new QAction("Problems Panel", this);
    m_actions.showProblemsPanel->setCheckable(true);
    m_actions.showProblemsPanel->setChecked(true);
    connect(m_actions.showProblemsPanel, &QAction::toggled, this, &MainWindow::toggleProblemsPanel);

    m_actions.showWelcomeView = new QAction("Welcome View", this);
    m_actions.showWelcomeView->setCheckable(true);
    connect(m_actions.showWelcomeView, &QAction::toggled, this, &MainWindow::toggleWelcomeView);

    // Tools
    m_actions.settings = new QAction(QIcon::fromTheme("preferences-system"), "Settings...", this);
    m_actions.settings->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_Comma));
    connect(m_actions.settings, &QAction::triggered, this, &MainWindow::showSettings);

    m_actions.about = new QAction("About PicoLab", this);
    connect(m_actions.about, &QAction::triggered, this, &MainWindow::showAbout);

    m_actions.aboutQt = new QAction("About Qt", this);
    connect(m_actions.aboutQt, &QAction::triggered, qApp, &QApplication::aboutQt);

    // Recent projects
    for (int i = 0; i < 10; ++i) {
        m_actions.recentProjects[i] = new QAction(this);
        m_actions.recentProjects[i]->setVisible(false);
        connect(m_actions.recentProjects[i], &QAction::triggered,
                this, [this, i]() {
                    openRecentProject(m_actions.recentProjects[i]->data().toString());
                });
    }
}

void MainWindow::setupMenus() {
    m_fileMenu = menuBar()->addMenu("&File");
    m_editMenu = menuBar()->addMenu("&Edit");
    m_buildMenu = menuBar()->addMenu("&Build");
    m_viewMenu = menuBar()->addMenu("&View");
    m_toolsMenu = menuBar()->addMenu("&Tools");
    m_helpMenu = menuBar()->addMenu("&Help");

    // File menu
    m_fileMenu->addAction(m_actions.newProject);
    m_fileMenu->addAction(m_actions.openProject);
    m_fileMenu->addAction(m_actions.saveProject);
    m_fileMenu->addAction(m_actions.closeProject);
    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actions.newFile);
    m_fileMenu->addAction(m_actions.openFile);
    m_fileMenu->addAction(m_actions.saveFile);
    m_fileMenu->addAction(m_actions.saveFileAs);
    m_fileMenu->addAction(m_actions.closeFile);
    m_fileMenu->addSeparator();

    m_recentProjectsMenu = m_fileMenu->addMenu("Recent Projects");
    for (int i = 0; i < 10; ++i) {
        m_recentProjectsMenu->addAction(m_actions.recentProjects[i]);
    }

    m_fileMenu->addSeparator();
    m_fileMenu->addAction(m_actions.exit);

    // Edit menu
    m_editMenu->addAction(m_actions.undo);
    m_editMenu->addAction(m_actions.redo);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_actions.cut);
    m_editMenu->addAction(m_actions.copy);
    m_editMenu->addAction(m_actions.paste);
    m_editMenu->addSeparator();
    m_editMenu->addAction(m_actions.find);
    m_editMenu->addAction(m_actions.replace);

    // Build menu
    m_buildMenu->addAction(m_actions.configure);
    m_buildMenu->addAction(m_actions.build);
    m_buildMenu->addAction(m_actions.rebuild);
    m_buildMenu->addAction(m_actions.clean);
    m_buildMenu->addSeparator();
    m_buildMenu->addAction(m_actions.cancelBuild);
    m_buildMenu->addSeparator();
    m_buildMenu->addAction(m_actions.flashUf2);
    m_buildMenu->addAction(m_actions.flashPicotool);
    m_buildMenu->addAction(m_actions.verifyFlash);
    m_buildMenu->addAction(m_actions.listDevices);

    // View menu
    m_viewMenu->addAction(m_actions.showProjectExplorer);
    m_viewMenu->addAction(m_actions.showOutputConsole);
    m_viewMenu->addAction(m_actions.showProblemsPanel);
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_actions.showWelcomeView);

    // Tools menu
    m_toolsMenu->addAction(m_actions.settings);

    // Help menu
    m_helpMenu->addAction(m_actions.about);
    m_helpMenu->addAction(m_actions.aboutQt);
}

void MainWindow::setupToolbars() {
    // File toolbar
    m_fileToolbar = addToolBar("File");
    m_fileToolbar->setObjectName("fileToolbar");
    m_fileToolbar->addAction(m_actions.newProject);
    m_fileToolbar->addAction(m_actions.openProject);
    m_fileToolbar->addAction(m_actions.saveProject);
    m_fileToolbar->addSeparator();
    m_fileToolbar->addAction(m_actions.newFile);
    m_fileToolbar->addAction(m_actions.openFile);
    m_fileToolbar->addAction(m_actions.saveFile);

    // Edit toolbar
    m_editToolbar = addToolBar("Edit");
    m_editToolbar->setObjectName("editToolbar");
    m_editToolbar->addAction(m_actions.undo);
    m_editToolbar->addAction(m_actions.redo);
    m_editToolbar->addSeparator();
    m_editToolbar->addAction(m_actions.cut);
    m_editToolbar->addAction(m_actions.copy);
    m_editToolbar->addAction(m_actions.paste);
    m_editToolbar->addSeparator();
    m_editToolbar->addAction(m_actions.find);

    // Build toolbar
    m_buildToolbar = addToolBar("Build");
    m_buildToolbar->setObjectName("buildToolbar");
    m_buildToolbar->addAction(m_actions.configure);
    m_buildToolbar->addAction(m_actions.build);
    m_buildToolbar->addAction(m_actions.rebuild);
    m_buildToolbar->addAction(m_actions.clean);
    m_buildToolbar->addSeparator();
    m_buildToolbar->addAction(m_actions.cancelBuild);
    m_buildToolbar->addSeparator();
    m_buildToolbar->addAction(m_actions.flashUf2);
    m_buildToolbar->addAction(m_actions.flashPicotool);
    m_buildToolbar->addAction(m_actions.verifyFlash);
    m_buildToolbar->addAction(m_actions.listDevices);

    // View toolbar
    m_viewToolbar = addToolBar("View");
    m_viewToolbar->setObjectName("viewToolbar");
    m_viewToolbar->addAction(m_actions.showProjectExplorer);
    m_viewToolbar->addAction(m_actions.showOutputConsole);
    m_viewToolbar->addAction(m_actions.showProblemsPanel);
}

void MainWindow::setupDockWidgets() {
    // Central widget - tabbed editors
    m_editorTabs = new QTabWidget(this);
    m_editorTabs->setTabsClosable(true);
    m_editorTabs->setMovable(true);
    m_editorTabs->setDocumentMode(true);
    connect(m_editorTabs, &QTabWidget::tabCloseRequested,
            this, [this](int index) {
                QWidget* widget = m_editorTabs->widget(index);
                if (auto* editor = qobject_cast<Editor*>(widget)) {
                    editor->closeFile();
                }
                m_editorTabs->removeTab(index);
                delete widget;
            });
    connect(m_editorTabs, &QTabWidget::currentChanged,
            this, [this](int index) {
                updateActions();
            });
    setCentralWidget(m_editorTabs);

    // Project Explorer
    m_projectExplorer = new ProjectExplorer(this);
    m_projectExplorerDock = new QDockWidget("Project Explorer", this);
    m_projectExplorerDock->setObjectName("projectExplorerDock");
    m_projectExplorerDock->setWidget(m_projectExplorer);
    m_projectExplorerDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(Qt::LeftDockWidgetArea, m_projectExplorerDock);

    // Output Console
    m_outputConsole = new OutputConsole(this);
    m_outputConsoleDock = new QDockWidget("Output", this);
    m_outputConsoleDock->setObjectName("outputConsoleDock");
    m_outputConsoleDock->setWidget(m_outputConsole);
    m_outputConsoleDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    addDockWidget(Qt::BottomDockWidgetArea, m_outputConsoleDock);

    // Problems Panel
    m_problemsPanel = new ProblemsPanel(this);
    m_problemsPanelDock = new QDockWidget("Problems", this);
    m_problemsPanelDock->setObjectName("problemsPanelDock");
    m_problemsPanelDock->setWidget(m_problemsPanel);
    m_problemsPanelDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    addDockWidget(Qt::BottomDockWidgetArea, m_problemsPanelDock);

    // Tabify output and problems
    tabifyDockWidget(m_outputConsoleDock, m_problemsPanelDock);
    m_outputConsoleDock->raise();

    // Welcome View (as central widget when no project)
    m_welcomeView = new WelcomeView(this);
    // We'll show it by setting as central widget temporarily
}

void MainWindow::setupStatusBar() {
    m_statusLabel = new QLabel("Ready");
    m_statusLabel->setMinimumWidth(200);
    statusBar()->addWidget(m_statusLabel, 1);

    m_cursorPositionLabel = new QLabel("Ln 1, Col 1");
    m_cursorPositionLabel->setMinimumWidth(120);
    m_cursorPositionLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    statusBar()->addPermanentWidget(m_cursorPositionLabel);

    m_buildStatusLabel = new QLabel();
    m_buildStatusLabel->setMinimumWidth(100);
    statusBar()->addPermanentWidget(m_buildStatusLabel);

    m_buildProgressBar = new QProgressBar();
    m_buildProgressBar->setMaximumWidth(200);
    m_buildProgressBar->setVisible(false);
    statusBar()->addPermanentWidget(m_buildProgressBar);
}

void MainWindow::setupConnections() {
    // Editor manager
    connect(m_editorManager.get(), &EditorManager::editorCreated,
            this, [this](Editor* editor) {
                addEditorTab(editor);
            });
    connect(m_editorManager.get(), &EditorManager::editorClosed,
            this, [this](Editor* editor) {
                removeEditorTab(editor);
            });
    connect(m_editorManager.get(), &EditorManager::currentEditorChanged,
            this, [this](Editor* editor) {
                if (editor) {
                    int index = m_editorTabs->indexOf(editor->widget());
                    if (index >= 0) {
                        m_editorTabs->setCurrentIndex(index);
                    }
                }
                updateActions();
            });

    // Project manager
    connect(m_projectManager.get(), &ProjectManager::projectOpened,
            this, [this](Project* project) {
                onProjectOpened(project);
            });
    connect(m_projectManager.get(), &ProjectManager::projectClosed,
            this, [this](Project* project) {
                onProjectClosed();
            });
    connect(m_projectManager.get(), &ProjectManager::recentProjectsChanged,
            this, &MainWindow::updateRecentProjectsMenu);

    // Build manager
    connect(m_buildManager.get(), &BuildManager::buildStarted,
            this, [this](BuildManager::BuildAction action) {
                onBuildStarted(action);
            });
    connect(m_buildManager.get(), &BuildManager::buildProgress,
            this, [this](const QString& message, int percent) {
                onBuildProgress(message, percent);
            });
    connect(m_buildManager.get(), &BuildManager::buildOutput,
            this, [this](const QString& line, bool isError) {
                m_outputConsole->appendOutput(line, isError);
            });
    connect(m_buildManager.get(), &BuildManager::buildFinished,
            this, [this](const BuildManager::BuildResult& result) {
                onBuildFinished(result);
            });

    // Editor tabs
    connect(m_editorTabs, &QTabWidget::currentChanged,
            this, [this](int index) {
                if (index >= 0) {
                    QWidget* widget = m_editorTabs->widget(index);
                    if (auto* editor = qobject_cast<Editor*>(widget)) {
                        m_editorManager->setCurrentEditor(editor);
                    }
                }
                updateActions();
            });
}

void MainWindow::restoreSettings() {
    Config::UISettings uiSettings = Config::instance().uiSettings();
    restoreGeometry(uiSettings.windowGeometry);
    restoreState(uiSettings.windowState);
}

void MainWindow::saveSettings() {
    Config::UISettings uiSettings = Config::instance().uiSettings();
    uiSettings.windowGeometry = saveGeometry();
    uiSettings.windowState = saveState();
    Config::instance().setUISettings(uiSettings);
    Config::instance().sync();
}

void MainWindow::applySettingsToUI() {
    Config::UISettings uiSettings = Config::instance().uiSettings();
    m_actions.showProjectExplorer->setChecked(true);
    m_actions.showOutputConsole->setChecked(true);
    m_actions.showProblemsPanel->setChecked(true);
    m_actions.showWelcomeView->setChecked(!m_projectManager->hasProject());
}

void MainWindow::updateWindowTitle() {
    QString title = "PicoLab";
    if (m_projectManager->hasProject()) {
        Project* project = m_projectManager->currentProject();
        if (project) {
            title = project->metadata().displayName + " - " + title;
            if (project->isModified()) {
                title += " *";
            }
        }
    }
    setWindowTitle(title);
}

void MainWindow::updateActions() {
    bool hasProject = m_projectManager->hasProject();
    bool hasEditor = m_editorManager->currentEditor() != nullptr;
    bool isBuilding = m_buildManager->isBuilding();

    m_actions.saveProject->setEnabled(hasProject);
    m_actions.closeProject->setEnabled(hasProject);
    m_actions.newFile->setEnabled(hasProject);
    m_actions.openFile->setEnabled(hasProject);
    m_actions.saveFile->setEnabled(hasEditor);
    m_actions.saveFileAs->setEnabled(hasEditor);
    m_actions.closeFile->setEnabled(hasEditor);

    m_actions.undo->setEnabled(hasEditor);
    m_actions.redo->setEnabled(hasEditor);
    m_actions.cut->setEnabled(hasEditor);
    m_actions.copy->setEnabled(hasEditor);
    m_actions.paste->setEnabled(hasEditor);
    m_actions.find->setEnabled(hasEditor);
    m_actions.replace->setEnabled(hasEditor);

    m_actions.configure->setEnabled(hasProject && !isBuilding);
    m_actions.build->setEnabled(hasProject && !isBuilding);
    m_actions.rebuild->setEnabled(hasProject && !isBuilding);
    m_actions.clean->setEnabled(hasProject && !isBuilding);
    m_actions.cancelBuild->setEnabled(isBuilding);

    // Flash actions need project and artifacts
    bool hasArtifacts = hasProject && m_projectManager->currentProject() &&
                       !m_buildManager->findUf2File(m_projectManager->currentProject()->activeBuildTarget()).isEmpty();
    m_actions.flashUf2->setEnabled(hasArtifacts && !isBuilding);
    m_actions.flashPicotool->setEnabled(hasProject && !isBuilding);
    m_actions.verifyFlash->setEnabled(hasProject && !isBuilding);
    m_actions.listDevices->setEnabled(!isBuilding);

    updateWindowTitle();
}

void MainWindow::addEditorTab(Editor* editor) {
    if (!editor) return;

    QWidget* widget = editor->widget();
    if (!widget) return;

    QString tabTitle = editor->filePath().isEmpty() ? "Untitled" : QFileInfo(editor->filePath()).fileName();
    if (editor->isModified()) tabTitle += " *";

    int index = m_editorTabs->addTab(widget, tabTitle);
    m_editorTabs->setCurrentIndex(index);

    // Connect editor signals for tab updates
    connect(editor, &Editor::fileOpened, this, [this, editor](const QString& path) {
        int index = m_editorTabs->indexOf(editor->widget());
        if (index >= 0) {
            m_editorTabs->setTabText(index, QFileInfo(path).fileName());
            m_editorTabs->setTabToolTip(index, path);
        }
        updateActions();
    });
    connect(editor, &Editor::fileSaved, this, [this, editor](const QString& path) {
        int index = m_editorTabs->indexOf(editor->widget());
        if (index >= 0) {
            m_editorTabs->setTabText(index, QFileInfo(path).fileName());
            m_editorTabs->setTabToolTip(index, path);
        }
    });
    connect(editor, &Editor::modifiedChanged, this, [this, editor](bool modified) {
        int index = m_editorTabs->indexOf(editor->widget());
        if (index >= 0) {
            QString title = m_editorTabs->tabText(index);
            if (modified && !title.endsWith(" *")) {
                m_editorTabs->setTabText(index, title + " *");
            } else if (!modified && title.endsWith(" *")) {
                m_editorTabs->setTabText(index, title.chopped(2));
            }
        }
        updateActions();
    });
}

void MainWindow::removeEditorTab(Editor* editor) {
    if (!editor) return;

    QWidget* widget = editor->widget();
    if (!widget) return;

    int index = m_editorTabs->indexOf(widget);
    if (index >= 0) {
        m_editorTabs->removeTab(index);
    }
}

void MainWindow::updateRecentProjectsMenu() {
    QStringList recent = m_projectManager->recentProjects();
    for (int i = 0; i < 10; ++i) {
        if (i < recent.size()) {
            QString path = recent[i];
            QString name = QFileInfo(path).baseName();
            m_actions.recentProjects[i]->setText(QString("&%1 %2").arg(i + 1).arg(name));
            m_actions.recentProjects[i]->setToolTip(path);
            m_actions.recentProjects[i]->setData(path);
            m_actions.recentProjects[i]->setVisible(true);
        } else {
            m_actions.recentProjects[i]->setVisible(false);
        }
    }
}

// Slot implementations
void MainWindow::newProject() {
    // Show new project dialog
    QString name = QFileDialog::getSaveFileName(this, "New Project",
        Paths::projectsDir(),
        "PicoLab Project (*.picolab)");
    if (name.isEmpty()) return;

    QFileInfo info(name);
    QString projectName = info.baseName();
    QString projectDir = info.absolutePath();

    if (m_projectManager->createProject(projectName, projectDir)) {
        m_statusLabel->setText(QString("Project created: %1").arg(projectName));
    }
}

void MainWindow::openProject() {
    QString file = QFileDialog::getOpenFileName(this, "Open Project",
        Paths::projectsDir(),
        "PicoLab Project (*.picolab)");
    if (file.isEmpty()) return;

    if (m_projectManager->openProject(file)) {
        m_statusLabel->setText(QString("Project opened: %1").arg(QFileInfo(file).baseName()));
    }
}

void MainWindow::saveProject() {
    if (m_projectManager->saveProject()) {
        m_statusLabel->setText("Project saved");
    }
}

void MainWindow::closeProject() {
    if (m_editorManager->editors().size() > 0) {
        // Check for modified files
        for (Editor* editor : m_editorManager->editors()) {
            if (editor->isModified()) {
                QMessageBox::StandardButton btn = QMessageBox::question(this,
                    "Unsaved Changes",
                    "There are unsaved files. Close anyway?",
                    QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
                if (btn != QMessageBox::Yes) return;
                break;
            }
        }
    }

    if (m_projectManager->closeProject()) {
        m_editorManager->closeAllEditors();
        m_statusLabel->setText("Project closed");
        toggleWelcomeView(true);
    }
}

void MainWindow::newFile() {
    Editor* editor = m_editorManager->createEditor();
    if (editor) {
        // Would show file type dialog
    }
}

void MainWindow::openFile() {
    QString file = QFileDialog::getOpenFileName(this, "Open File",
        m_projectManager->hasProject() ? m_projectManager->currentProject()->projectDir() : QCoreApplication::applicationDirPath(),
        "C/C++ Files (**.c *.h *.cpp *.hpp);;CMake Files (*.cmake *.txt);;All Files (*)");
    if (file.isEmpty()) return;

    Editor* editor = m_editorManager->openFile(file);
    if (!editor) {
        QMessageBox::warning(this, "Error", "Failed to open file: " + file);
    }
}

void MainWindow::saveFile() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) {
        editor->saveFile();
    }
}

void MainWindow::saveFileAs() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) {
        QString file = QFileDialog::getSaveFileName(this, "Save File As",
            editor->filePath().isEmpty() ? QCoreApplication::applicationDirPath() : editor->filePath(),
            "C/C++ Files (*.c *.h *.cpp *.hpp);;All Files (*)");
        if (!file.isEmpty()) {
            editor->saveFileAs(file);
        }
    }
}

void MainWindow::closeFile() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) {
        m_editorManager->closeEditor(editor);
    }
}

void MainWindow::undo() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) editor->widget()->undo();
}

void MainWindow::redo() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) editor->widget()->redo();
}

void MainWindow::cut() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) editor->widget()->cut();
}

void MainWindow::copy() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) editor->widget()->copy();
}

void MainWindow::paste() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) editor->widget()->paste();
}

void MainWindow::find() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) {
        // Would show find dialog
    }
}

void MainWindow::replace() {
    Editor* editor = m_editorManager->currentEditor();
    if (editor) {
        // Would show replace dialog
    }
}

void MainWindow::configureProject() {
    if (m_projectManager->hasProject()) {
        m_buildManager->build(m_projectManager->currentProject(), BuildManager::BuildAction::Configure);
    }
}

void MainWindow::buildProject() {
    if (m_projectManager->hasProject()) {
        m_buildManager->build(m_projectManager->currentProject(), BuildManager::BuildAction::Build);
    }
}

void MainWindow::cleanProject() {
    if (m_projectManager->hasProject()) {
        m_buildManager->build(m_projectManager->currentProject(), BuildManager::BuildAction::Clean);
    }
}

void MainWindow::rebuildProject() {
    if (m_projectManager->hasProject()) {
        m_buildManager->build(m_projectManager->currentProject(), BuildManager::BuildAction::Rebuild);
    }
}

void MainWindow::cancelBuild() {
    m_buildManager->cancel();
}

void MainWindow::flashUf2() {
    if (!m_projectManager->hasProject()) return;

    Project* project = m_projectManager->currentProject();
    QString targetName = project->activeBuildTarget();
    if (targetName.isEmpty()) return;

    QString uf2Path = m_buildManager->findUf2File(targetName);
    if (uf2Path.isEmpty()) {
        QMessageBox::warning(this, "No UF2 File", "No UF2 artifact found. Build the project first.");
        return;
    }

    m_statusLabel->setText("Flashing via UF2...");
    m_outputConsole->appendOutput("Flashing " + uf2Path + " via UF2 drag-and-drop...", false);

    QString error;
    bool success = BuildManager::flashViaUf2(uf2Path, &error);

    if (success) {
        m_statusLabel->setText("Flash successful (UF2)");
        m_outputConsole->appendOutput("Flash completed successfully!", false);
    } else {
        m_statusLabel->setText("Flash failed");
        m_outputConsole->appendOutput("Flash failed: " + error, true);
        QMessageBox::critical(this, "Flash Failed", error);
    }
}

void MainWindow::flashPicotool() {
    if (!m_projectManager->hasProject()) return;

    Project* project = m_projectManager->currentProject();
    QString targetName = project->activeBuildTarget();
    if (targetName.isEmpty()) return;

    QString elfPath = m_buildManager->findElfFile(targetName);
    if (elfPath.isEmpty()) {
        QMessageBox::warning(this, "No ELF File", "No ELF artifact found. Build the project first.");
        return;
    }

    m_statusLabel->setText("Flashing via picotool...");
    m_outputConsole->appendOutput("Flashing " + elfPath + " via picotool...", false);

    QString error;
    bool success = BuildManager::flashViaPicotool(elfPath, &error);

    if (success) {
        m_statusLabel->setText("Flash successful (picotool)");
        m_outputConsole->appendOutput("Flash completed successfully!", false);
    } else {
        m_statusLabel->setText("Flash failed");
        m_outputConsole->appendOutput("Flash failed: " + error, true);
        QMessageBox::critical(this, "Flash Failed", error);
    }
}

void MainWindow::verifyFlash() {
    if (!m_projectManager->hasProject()) return;

    Project* project = m_projectManager->currentProject();
    QString targetName = project->activeBuildTarget();
    if (targetName.isEmpty()) return;

    QString elfPath = m_buildManager->findElfFile(targetName);
    if (elfPath.isEmpty()) {
        QMessageBox::warning(this, "No ELF File", "No ELF artifact found. Build the project first.");
        return;
    }

    m_statusLabel->setText("Verifying flash...");
    m_outputConsole->appendOutput("Verifying " + elfPath + " on device...", false);

    QString error;
    bool success = BuildManager::verifyFlash(elfPath, &error);

    if (success) {
        m_statusLabel->setText("Flash verified");
        m_outputConsole->appendOutput("Flash verification passed!", false);
    } else {
        m_statusLabel->setText("Verification failed");
        m_outputConsole->appendOutput("Verification failed: " + error, true);
        QMessageBox::critical(this, "Verification Failed", error);
    }
}

void MainWindow::listDevices() {
    m_statusLabel->setText("Listing devices...");
    m_outputConsole->appendOutput("Scanning for Pico devices...", false);

    QString error;
    QList<BuildManager::DeviceInfo> devices = BuildManager::listDevices(&error);

    if (devices.isEmpty()) {
        m_outputConsole->appendOutput("No devices found. " + error, false);
    } else {
        for (const auto& dev : devices) {
            QString info = QString("Device: %1, Board: %2, Flash: %3, Bootloader: %4")
                .arg(dev.serial).arg(dev.boardId).arg(dev.flashSize).arg(dev.isBootloader ? "Yes" : "No");
            m_outputConsole->appendOutput(info, false);
        }
        m_statusLabel->setText(QString("Found %1 device(s)").arg(devices.size()));
    }
}

void MainWindow::toggleProjectExplorer(bool checked) {
    m_projectExplorerDock->setVisible(checked);
}

void MainWindow::toggleOutputConsole(bool checked) {
    m_outputConsoleDock->setVisible(checked);
}

void MainWindow::toggleProblemsPanel(bool checked) {
    m_problemsPanelDock->setVisible(checked);
}

void MainWindow::toggleWelcomeView(bool checked) {
    if (checked && !m_projectManager->hasProject()) {
        setCentralWidget(m_welcomeView);
        m_editorTabs->hide();
    } else if (!checked || m_projectManager->hasProject()) {
        setCentralWidget(m_editorTabs);
        m_editorTabs->show();
        m_welcomeView->hide();
    }
    m_actions.showWelcomeView->setChecked(checked);
}

void MainWindow::showSettings() {
    SettingsDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        // Apply settings
        m_editorManager->applySettingsToAll(Config::instance().editorSettings());
    }
}

void MainWindow::showAbout() {
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::openRecentProject(const QString& path) {
    if (QFile::exists(path)) {
        m_projectManager->openProject(path);
    } else {
        QMessageBox::warning(this, "Project Not Found",
            "The project file no longer exists:\n" + path);
        m_projectManager->removeRecentProject(path);
    }
}

void MainWindow::onProjectOpened(Project* project) {
    Q_UNUSED(project);
    toggleWelcomeView(false);
    m_projectExplorer->setProject(project);
    updateActions();
    m_statusLabel->setText(QString("Project loaded: %1").arg(project->metadata().displayName));
}

void MainWindow::onProjectClosed() {
    m_projectExplorer->setProject(nullptr);
    toggleWelcomeView(true);
    updateActions();
    m_statusLabel->setText("No project open");
}

void MainWindow::onBuildStarted(BuildManager::BuildAction action) {
    QString actionStr;
    switch (action) {
        case BuildManager::BuildAction::Configure: actionStr = "Configuring"; break;
        case BuildManager::BuildAction::Build: actionStr = "Building"; break;
        case BuildManager::BuildAction::Clean: actionStr = "Cleaning"; break;
        case BuildManager::BuildAction::Rebuild: actionStr = "Rebuilding"; break;
        case BuildManager::BuildAction::Install: actionStr = "Installing"; break;
    }

    m_buildStatusLabel->setText(actionStr + "...");
    m_buildProgressBar->setVisible(true);
    m_buildProgressBar->setRange(0, 0); // Indeterminate
    m_statusLabel->setText(actionStr + " project...");
    updateActions();
}

void MainWindow::onBuildProgress(const QString& message, int percent) {
    m_statusLabel->setText(message);
    if (percent >= 0) {
        m_buildProgressBar->setRange(0, 100);
        m_buildProgressBar->setValue(percent);
    }
}

void MainWindow::onBuildFinished(const BuildManager::BuildResult& result) {
    m_buildProgressBar->setVisible(false);

    if (result.status == BuildManager::BuildStatus::Success) {
        m_buildStatusLabel->setText("Build Successful");
        m_buildStatusLabel->setStyleSheet("color: green;");
        m_statusLabel->setText("Build completed successfully");

        if (!result.artifacts.isEmpty()) {
            QString artifacts = result.artifacts.join(", ");
            m_outputConsole->appendOutput("Generated artifacts: " + artifacts, false);
        }
    } else if (result.status == BuildManager::BuildStatus::Failed) {
        m_buildStatusLabel->setText("Build Failed");
        m_buildStatusLabel->setStyleSheet("color: red;");
        m_statusLabel->setText("Build failed");
    } else if (result.status == BuildManager::BuildStatus::Cancelled) {
        m_buildStatusLabel->setText("Build Cancelled");
        m_buildStatusLabel->setStyleSheet("color: orange;");
        m_statusLabel->setText("Build cancelled");
    }

    updateActions();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    // Check for modified files
    for (Editor* editor : m_editorManager->editors()) {
        if (editor->isModified()) {
            QMessageBox::StandardButton btn = QMessageBox::question(this,
                "Unsaved Changes",
                "There are unsaved files. Exit anyway?",
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
            if (btn != QMessageBox::Yes) {
                event->ignore();
                return;
            }
            break;
        }
    }

    saveSettings();
    Config::instance().sync();
    event->accept();
}

} // namespace picolab