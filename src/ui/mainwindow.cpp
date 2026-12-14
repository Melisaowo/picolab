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
#include "projectwizard.h"
#include "debuggerview.h"
#include "gdb/rsp_server.h"
#include "physics_engine.h"
#include "firmware_interface.h"
#include "mavlink_interface.h"
#include "visualization.h"
#include "emulator_bridge.h"
#include <QActionGroup>
#include <QRandomGenerator>
#include "serialmonitor.h"
#include "peripheralview.h"
#include "emulator.h"
#include "config.h"
#include "paths.h"
#include "logger.h"
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QSettings>
#include <QCloseEvent>
#include <QVBoxLayout>
#include <QSplitter>
#include <QToolButton>
#include <QTabBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QMenu>
#include <QDirIterator>
#include <QDesktopServices>
#include <QUrl>

// Force the stylesheet resource out of the static library archive (linkers
// drop unreferenced archive members, resources included).
static void initPicoLabResources() {
    Q_INIT_RESOURCE(picolab);
}

namespace picolab {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle("PicoLab");
    setMinimumSize(760, 500);
    resize(1180, 760);

    // Initialize managers
    m_editorManager = std::make_unique<EditorManager>(this);
    m_projectManager = std::make_unique<ProjectManager>(this);
    m_buildManager = std::make_unique<BuildManager>(this);

    // Firmware emulator (driven by the Emulate menu)
    m_emulator = std::make_unique<Emulator>();
    m_emulationTimer = new QTimer(this);
    m_emulationTimer->setInterval(16);
    connect(m_emulationTimer, &QTimer::timeout, this, &MainWindow::onEmulationTick);

    setupActions();
    setupMenus();
    setupToolbars();
    setupDockWidgets();
    setupStatusBar();
    setupConnections();
    restoreSettings();

    // Apply initial settings
    applySettingsToUI();
    updateActions();

    LOG_INFO("MainWindow initialized");
}

MainWindow::~MainWindow() {
    // ProjectManager closes the project during member destruction.
    disconnect(m_projectManager.get(), nullptr, this, nullptr);
    saveSettings();
    m_editorManager->closeAllEditors();
    LOG_INFO("MainWindow destroyed");
}

void MainWindow::initialize() {
    // Initialize paths
    Paths::initialize();

    // Initialize config
    Config::initialize("PicoLab", "PicoLab");

    // Apply configured settings to the live components
    applySettingsToComponents();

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
    m_actions.newProject->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));
    m_actions.newProject->setStatusTip("Create a new PicoLab project");
    connect(m_actions.newProject, &QAction::triggered, this, &MainWindow::newProject);

    m_actions.openProject = new QAction(QIcon::fromTheme("document-open"), "Open Project...", this);
    m_actions.openProject->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
    m_actions.openProject->setStatusTip("Open an existing project");
    connect(m_actions.openProject, &QAction::triggered, this, &MainWindow::openProject);

    m_actions.saveProject = new QAction(QIcon::fromTheme("document-save"), "Save Project", this);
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
    m_actions.build->setToolTip("Build firmware (Ctrl+B)");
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

    m_actions.showWelcomeView = new QAction("Welcome Screen", this);
    m_actions.showWelcomeView->setCheckable(true);
    connect(m_actions.showWelcomeView, &QAction::toggled, this, &MainWindow::toggleWelcomeView);

    // Emulation actions
    m_actions.emulateRun = new QAction(QIcon::fromTheme("media-playback-start"), "Run Emulation", this);
    m_actions.emulateRun->setShortcut(QKeySequence(Qt::Key_F5));
    m_actions.emulateRun->setToolTip("Run firmware in the emulator (F5)");
    m_actions.emulateRun->setStatusTip("Load the built firmware and run it in the emulator");
    connect(m_actions.emulateRun, &QAction::triggered, this, &MainWindow::runEmulation);

    m_actions.emulatePause = new QAction(QIcon::fromTheme("media-playback-pause"), "Pause", this);
    m_actions.emulatePause->setShortcut(QKeySequence(Qt::Key_F6));
    m_actions.emulatePause->setStatusTip("Pause or resume emulation");
    connect(m_actions.emulatePause, &QAction::triggered, this, &MainWindow::pauseEmulation);

    m_actions.emulateStop = new QAction(QIcon::fromTheme("media-playback-stop"), "Stop", this);
    m_actions.emulateStop->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F5));
    m_actions.emulateStop->setStatusTip("Stop emulation");
    connect(m_actions.emulateStop, &QAction::triggered, this, &MainWindow::stopEmulation);

    m_actions.emulateReset = new QAction(QIcon::fromTheme("view-refresh"), "Reset", this);
    m_actions.emulateReset->setShortcut(QKeySequence(Qt::Key_F7));
    m_actions.emulateReset->setStatusTip("Reload the firmware and reset the MCU");
    connect(m_actions.emulateReset, &QAction::triggered, this, &MainWindow::resetEmulation);

    // Debug
    m_actions.debugGdbServer = new QAction(QIcon::fromTheme("applications-debugging"), "GDB Server", this);
    m_actions.debugGdbServer->setCheckable(true);
    m_actions.debugGdbServer->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G));
    m_actions.debugGdbServer->setStatusTip("Serve the GDB Remote Serial Protocol on TCP port 3333 (attach: target remote :3333)");
    connect(m_actions.debugGdbServer, &QAction::triggered, this, &MainWindow::toggleGdbServer);

    // Example flight simulation (built-in PID controller - an example only;
    // the user's own C firmware is the real flight controller)
    m_actions.flightMonitor = new QAction(QIcon::fromTheme("applications-engineering"), "Flight Monitor", this);
    m_actions.flightMonitor->setStatusTip("Open the quadcopter flight monitor (3D view, attitude, motors, battery, telemetry)");
    connect(m_actions.flightMonitor, &QAction::triggered, this, &MainWindow::showFlightMonitor);

    m_actions.flightSimRun = new QAction(QIcon::fromTheme("media-playback-start"), "Run Example Flight Sim", this);
    m_actions.flightSimRun->setCheckable(true);
    m_actions.flightSimRun->setStatusTip("Run the built-in example PID flight controller (example only)");
    connect(m_actions.flightSimRun, &QAction::triggered, this, &MainWindow::toggleFlightSim);

    m_actions.flightSimReset = new QAction(QIcon::fromTheme("view-refresh"), "Reset Flight Sim", this);
    m_actions.flightSimReset->setStatusTip("Reset the quadcopter physics to the initial state");
    connect(m_actions.flightSimReset, &QAction::triggered, this, &MainWindow::resetFlightSim);

    m_actions.flightSimLink = new QAction(QIcon::fromTheme("media-seek-forward"), "Quadcopter Loop (Firmware <-> Physics)", this);
    m_actions.flightSimLink->setCheckable(true);
    m_actions.flightSimLink->setStatusTip("While emulating: feed physics IMU data to the MPU6050 and map firmware PWM outputs to the quadcopter motors");
    connect(m_actions.flightSimLink, &QAction::triggered, this, &MainWindow::toggleQuadLoop);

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
    m_emulateMenu = menuBar()->addMenu("&Emulate");
    m_debugMenu = menuBar()->addMenu("&Debug");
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

    // Basic formatting support (spec 10.1) via clang-format
    m_editMenu->addSeparator();
    m_actions.formatDocument = new QAction(tr("Format Document"), this);
    m_actions.formatDocument->setShortcut(QKeySequence(Qt::SHIFT | Qt::ALT | Qt::Key_F));
    m_actions.formatDocument->setStatusTip(tr("Format the current document with clang-format"));
    connect(m_actions.formatDocument, &QAction::triggered, this, &MainWindow::formatDocument);
    m_editMenu->addAction(m_actions.formatDocument);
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

    // Emulate menu
    m_emulateMenu->addAction(m_actions.emulateRun);
    m_emulateMenu->addAction(m_actions.emulatePause);
    m_emulateMenu->addAction(m_actions.emulateStop);
    m_emulateMenu->addAction(m_actions.emulateReset);

    // Example flight simulation
    m_emulateMenu->addSeparator();
    m_emulateMenu->addAction(m_actions.flightMonitor);
    m_emulateMenu->addAction(m_actions.flightSimRun);
    m_emulateMenu->addAction(m_actions.flightSimReset);
    m_emulateMenu->addAction(m_actions.flightSimLink);
    m_emulateMenu->addSeparator();
    QMenu* speedMenu = m_emulateMenu->addMenu("Simulation Speed");
    auto* speedGroup = new QActionGroup(this);
    speedGroup->setExclusive(true);
    const QStringList speedLabels = {"0.25x", "0.5x", "1x", "2x"};
    const QList<double> speedValues = {0.25, 0.5, 1.0, 2.0};
    for (int i = 0; i < speedLabels.size(); ++i) {
        QAction* speedAction = speedMenu->addAction(speedLabels[i]);
        speedAction->setCheckable(true);
        speedAction->setData(speedValues[i]);
        speedAction->setChecked(i == 2);
        speedGroup->addAction(speedAction);
        m_actions.simSpeedActions[i] = speedAction;
    }
    connect(speedGroup, &QActionGroup::triggered, this, &MainWindow::setSimSpeed);

    // Disturbances (spec 12.10): wind, motor failure, battery voltage
    QMenu* disturbMenu = m_emulateMenu->addMenu("Disturbances");

    QMenu* windMenu = disturbMenu->addMenu("Wind");
    auto* windGroup = new QActionGroup(this);
    windGroup->setExclusive(true);
    const QStringList windLabels = {"None", "Light (3 m/s)", "Strong (8 m/s)"};
    const QList<double> windSpeeds = {0.0, 3.0, 8.0};
    for (int i = 0; i < windLabels.size(); ++i) {
        QAction* a = windMenu->addAction(windLabels[i]);
        a->setCheckable(true);
        a->setData(windSpeeds[i]);
        a->setChecked(i == 0);
        windGroup->addAction(a);
    }
    connect(windGroup, &QActionGroup::triggered, this, &MainWindow::applyWindPreset);

    QMenu* motorMenu = disturbMenu->addMenu("Motor Failure");
    auto* motorGroup = new QActionGroup(this);
    motorGroup->setExclusive(true);
    for (int i = -1; i < 4; ++i) {
        QAction* a = motorMenu->addAction(i < 0 ? QStringLiteral("None")
                                                : QString("Motor %1").arg(i + 1));
        a->setCheckable(true);
        a->setData(i);
        a->setChecked(i == -1);
        motorGroup->addAction(a);
    }
    connect(motorGroup, &QActionGroup::triggered, this, &MainWindow::applyMotorFailure);

    QMenu* batteryMenu = disturbMenu->addMenu("Battery");
    auto* batteryGroup = new QActionGroup(this);
    batteryGroup->setExclusive(true);
    const QStringList batteryLabels = {"Model (default)", "Full (16.8 V)", "Low (14.0 V)"};
    const QList<double> batteryVolts = {0.0, 16.8, 14.0};
    for (int i = 0; i < batteryLabels.size(); ++i) {
        QAction* a = batteryMenu->addAction(batteryLabels[i]);
        a->setCheckable(true);
        a->setData(batteryVolts[i]);
        a->setChecked(i == 0);
        batteryGroup->addAction(a);
    }
    connect(batteryGroup, &QActionGroup::triggered, this, &MainWindow::applyBatteryPreset);

    disturbMenu->addSeparator();
    QAction* randomTiltAction = disturbMenu->addAction("Reset with Random Tilt");
    connect(randomTiltAction, &QAction::triggered, this, &MainWindow::resetWithRandomTilt);

    // Debug menu
    m_debugMenu->addAction(m_actions.debugGdbServer);

    // View menu
    // Panel toggles are added once their docks exist.

    // Tools menu
    m_toolsMenu->addAction(m_actions.settings);

    // Help menu
    m_helpMenu->addAction(m_actions.about);
    m_helpMenu->addAction(m_actions.aboutQt);
}

void MainWindow::setupToolbars() {
    m_workspaceToolbar = addToolBar("Workspace");
    m_workspaceToolbar->setObjectName("workspaceToolbar");
    m_workspaceToolbar->setMovable(false);
    m_workspaceToolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    m_actions.openProject->setIconText("Open Project");
    m_workspaceToolbar->addAction(m_actions.openProject);
    m_workspaceToolbar->addAction(m_actions.saveFile);
    m_workspaceToolbar->addSeparator();
    m_workspaceToolbar->addAction(m_actions.build);
    m_workspaceToolbar->widgetForAction(m_actions.build)->setObjectName("buildButton");
    m_workspaceToolbar->addAction(m_actions.cancelBuild);
    m_actions.emulateRun->setIconText("Run");
    m_workspaceToolbar->addAction(m_actions.emulateRun);
    m_workspaceToolbar->addAction(m_actions.emulatePause);
    m_workspaceToolbar->addAction(m_actions.emulateStop);

    auto* flash = new QToolButton(m_workspaceToolbar);
    flash->setText("Flash");
    flash->setToolButtonStyle(Qt::ToolButtonTextOnly);
    flash->setPopupMode(QToolButton::InstantPopup);
    auto* flashMenu = new QMenu(flash);
    flashMenu->addActions({m_actions.flashUf2, m_actions.flashPicotool,
                           m_actions.verifyFlash, m_actions.listDevices});
    flash->setMenu(flashMenu);
    m_workspaceToolbar->addWidget(flash);

    auto* spacer = new QWidget(m_workspaceToolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_workspaceToolbar->addWidget(spacer);

    auto* panels = new QToolButton(m_workspaceToolbar);
    panels->setText("Panels");
    panels->setToolButtonStyle(Qt::ToolButtonTextOnly);
    panels->setPopupMode(QToolButton::InstantPopup);
    panels->setMenu(m_viewMenu);
    m_workspaceToolbar->addWidget(panels);
    m_actions.settings->setIconText("Settings");
    m_workspaceToolbar->addAction(m_actions.settings);
}

void MainWindow::setupDockWidgets() {
    // Central widget - tabbed editors
    m_editorTabs = new QTabWidget(this);
    m_editorTabs->setTabsClosable(true);
    m_editorTabs->setMovable(true);
    m_editorTabs->setDocumentMode(true);
    m_editorTabs->setUsesScrollButtons(true);
    m_editorTabs->tabBar()->setProperty("role", "editor");
    m_editorTabs->setObjectName("editorTabs");
    connect(m_editorTabs, &QTabWidget::tabCloseRequested,
            this, [this](int index) {
                QWidget* widget = m_editorTabs->widget(index);
                for (auto* editor : m_editorManager->editors()) {
                    if (editor->widget() == widget && editor->closeFile()) {
                        m_editorManager->closeEditor(editor);
                        break;
                    }
                }
            });
    // Central container: welcome view and editor tabs swap via a stack.
    // Never swap them via setCentralWidget - that DELETES the replaced
    // widget and left a dangling pointer behind (project-open crash).
    m_centralStack = new QStackedWidget(this);
    m_centralStack->addWidget(m_editorTabs);
    m_emptyEditor = new QWidget(m_centralStack);
    auto* emptyLayout = new QVBoxLayout(m_emptyEditor);
    emptyLayout->setAlignment(Qt::AlignCenter);
    auto* emptyLabel = new QLabel("Open a file from Project Explorer to start editing.", m_emptyEditor);
    emptyLabel->setObjectName("emptyEditorMessage");
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setWordWrap(true);
    emptyLayout->addWidget(emptyLabel);
    auto* openFileButton = new QPushButton("Open File…", m_emptyEditor);
    connect(openFileButton, &QPushButton::clicked, this, &MainWindow::openFile);
    emptyLayout->addWidget(openFileButton, 0, Qt::AlignHCenter);
    m_centralStack->addWidget(m_emptyEditor);
    setCentralWidget(m_centralStack);

    // Project Explorer
    m_projectExplorer = new ProjectExplorer(this);
    m_projectExplorerDock = new QDockWidget("Project Explorer", this);
    m_projectExplorerDock->setObjectName("projectExplorerDock");
    m_projectExplorerStack = new QStackedWidget(m_projectExplorerDock);
    m_projectExplorerStack->setMinimumWidth(178);
    auto* noProject = new QLabel("No project open", m_projectExplorerStack);
    noProject->setObjectName("emptyEditorMessage");
    noProject->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    noProject->setMargin(16);
    m_projectExplorerStack->addWidget(noProject);
    m_projectExplorerStack->addWidget(m_projectExplorer);
    m_projectExplorerDock->setWidget(m_projectExplorerStack);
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

    // Serial Monitor (terminal view, tabbed next to Output/Problems)
    m_serialMonitor = new SerialMonitor(this);
    m_serialMonitorDock = new QDockWidget("Serial Monitor", this);
    m_serialMonitorDock->setObjectName("serialMonitorDock");
    m_serialMonitorDock->setWidget(m_serialMonitor);
    m_serialMonitorDock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::TopDockWidgetArea);
    addDockWidget(Qt::BottomDockWidgetArea, m_serialMonitorDock);
    tabifyDockWidget(m_problemsPanelDock, m_serialMonitorDock);

    // Peripheral View (live register view during emulation)
    m_peripheralView = new PeripheralView(this);
    m_peripheralView->setEmulator(m_emulator.get());
    m_peripheralViewDock = new QDockWidget("Peripherals", this);
    m_peripheralViewDock->setObjectName("peripheralViewDock");
    m_peripheralViewDock->setWidget(m_peripheralView);
    m_peripheralViewDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_peripheralViewDock);

    // Debugger dock (registers / memory / session log + GDB server status)
    m_debuggerView = new DebuggerView(this);
    m_debuggerView->setEmulator(m_emulator.get());
    m_debuggerViewDock = new QDockWidget("Debugger", this);
    m_debuggerViewDock->setObjectName("debuggerViewDock");
    m_debuggerViewDock->setWidget(m_debuggerView);
    m_debuggerViewDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, m_debuggerViewDock);
    tabifyDockWidget(m_peripheralViewDock, m_debuggerViewDock);
    m_viewMenu->addAction(m_projectExplorerDock->toggleViewAction());
    m_viewMenu->addSeparator();
    m_viewMenu->addActions({m_outputConsoleDock->toggleViewAction(), m_problemsPanelDock->toggleViewAction(),
                            m_serialMonitorDock->toggleViewAction()});
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_peripheralViewDock->toggleViewAction());
    m_viewMenu->addAction(m_debuggerViewDock->toggleViewAction());
    m_viewMenu->addSeparator();
    m_viewMenu->addAction(m_actions.showWelcomeView);

    setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    resizeDocks({m_projectExplorerDock}, {230}, Qt::Horizontal);
    resizeDocks({m_outputConsoleDock}, {185}, Qt::Vertical);
    m_outputConsoleDock->hide();
    m_problemsPanelDock->hide();
    m_serialMonitorDock->hide();
    m_peripheralViewDock->hide();
    m_debuggerViewDock->hide();

    // Welcome View (shown when no project is open)
    m_welcomeView = new WelcomeView(this);
    m_centralStack->addWidget(m_welcomeView);
    toggleWelcomeView(true);
}

void MainWindow::setupStatusBar() {
    m_statusLabel = new QLabel("Ready");
    m_statusLabel->setMinimumWidth(0);
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    statusBar()->addWidget(m_statusLabel, 1);

    m_cursorPositionLabel = new QLabel();
    m_cursorPositionLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    statusBar()->addPermanentWidget(m_cursorPositionLabel);

    m_buildStatusLabel = new QLabel();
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
                    m_cursorPositionLabel->setText(QString("Ln %1, Col %2")
                        .arg(editor->widget()->currentLine()).arg(editor->widget()->currentColumn()));
                } else {
                    m_cursorPositionLabel->clear();
                }
                updateActions();
            });

    // Project manager
    connect(m_projectManager.get(), &ProjectManager::projectOpened,
            this, [this](Project* project) {
                onProjectOpened(project);
            });
    connect(m_projectManager.get(), &ProjectManager::currentProjectChanged,
            this, [this](Project* project) {
                if (!project) onProjectClosed();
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
    // Connect build parser messages to problems panel (using lambda for type conversion)
    connect(m_buildManager.get(), &BuildManager::messageParsed,
            m_problemsPanel, [this](const BuildParser::ParsedMessage& msg) {
                m_problemsPanel->addProblem(msg);
            });
    // Click-to-jump: resolve build-relative paths against the project tree
    connect(m_problemsPanel, &ProblemsPanel::problemActivated,
            this, [this](const QString& file, int line, int column) {
                QString resolved = resolveSourcePath(file);
                if (resolved.isEmpty()) {
                    m_statusLabel->setText("Source file not found: " + file);
                    return;
                }
                m_editorManager->openFileAtLine(resolved, line, column);
                if (m_editorManager->findEditorByFilePath(resolved)) {
                    toggleWelcomeView(false);
                }
                m_statusLabel->setText(QString("Jumped to %1:%2").arg(file).arg(line));
            });

    // Editor tabs
    connect(m_editorTabs, &QTabWidget::currentChanged,
            this, [this](int index) {
                if (index >= 0) {
                    QWidget* widget = m_editorTabs->widget(index);
                    for (auto* editor : m_editorManager->editors()) {
                        if (editor->widget() == widget) {
                            m_editorManager->setCurrentEditor(editor);
                            break;
                        }
                    }
                }
                updateActions();
            });

    connect(m_projectExplorer, &ProjectExplorer::fileOpened, this, [this](const QString& path) {
        if (!m_editorManager->openFile(path)) {
            QMessageBox::warning(this, "Error", "Failed to open file: " + path);
        } else {
            toggleWelcomeView(false);
        }
    });

    // Welcome view shortcuts
    connect(m_welcomeView, &WelcomeView::newProjectRequested, this, &MainWindow::newProject);
    connect(m_welcomeView, &WelcomeView::openProjectRequested, this, &MainWindow::openProject);
    connect(m_welcomeView, &WelcomeView::openRecentProject, this, &MainWindow::openRecentProject);
    connect(m_welcomeView, &WelcomeView::openSettingsRequested, this, &MainWindow::showSettings);

    // Emulator status
    connect(m_emulator.get(), &Emulator::stateChanged,
            this, [this](Emulator::State state) {
                switch (state) {
                    case Emulator::State::Running:
                        m_peripheralView->startLiveUpdates();
                        m_debuggerView->startLiveUpdates();
                        m_statusLabel->setText("Emulation running");
                        break;
                    case Emulator::State::Paused:
                        m_peripheralView->stopLiveUpdates();
                        m_debuggerView->stopLiveUpdates();
                        m_debuggerView->refresh();
                        m_statusLabel->setText("Emulation paused");
                        break;
                    case Emulator::State::Stopped:
                        m_peripheralView->stopLiveUpdates();
                        m_debuggerView->stopLiveUpdates();
                        m_debuggerView->refresh();
                        break;
                    case Emulator::State::Error:
                        m_peripheralView->stopLiveUpdates();
                        m_debuggerView->stopLiveUpdates();
                        m_debuggerView->refresh();
                        break;
                }
                updateActions();
            });
    connect(m_emulator.get(), &Emulator::errorOccurred,
            this, [this](const QString& error) {
                m_outputConsole->appendOutput("Emulator error: " + error, true);
                m_debuggerView->log("Emulator error: " + error);
            });
    connect(m_emulator.get(), &Emulator::executionStopped,
            this, [this](uint32_t pc, const QString& reason) {
                m_statusLabel->setText(
                    QString("Emulation stopped at 0x%1: %2").arg(pc, 8, 16, QChar('0')).arg(reason));
                m_debuggerView->log(
                    QString("Execution stopped at 0x%1: %2").arg(pc, 8, 16, QChar('0')).arg(reason));
                m_debuggerView->refresh();
            });
    connect(m_emulator.get(), &Emulator::breakpointHit,
            this, [this](uint32_t address) {
                m_debuggerView->log(
                    QString("Breakpoint hit at 0x%1").arg(address, 8, 16, QChar('0')));
                m_debuggerView->refresh();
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
    statusBar()->setVisible(uiSettings.showStatusBar);
    m_workspaceToolbar->setVisible(uiSettings.showToolBar);
}

QString MainWindow::loadStylesheet(const QString& theme) {
    initPicoLabResources();
    QString style;
    QFile styleFile(":/styles/picolab.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        style = QTextStream(&styleFile).readAll();
    } else {
        // Fallback: filesystem location (development builds)
        QFile devStyleFile(picolab::Paths::appDataDir() + "/../resources/styles/picolab.qss");
        if (devStyleFile.open(QFile::ReadOnly | QFile::Text)) {
            style = QTextStream(&devStyleFile).readAll();
        }
    }

    if (theme.compare("light", Qt::CaseInsensitive) == 0) {
        // DESIGN_PLAN light theme: inverted luminance, same hue relationships.
        // The stylesheet is written with the dark palette; substitute the
        // palette hexes so every rule (including future ones) follows along.
        style.replace("#0D0F11", "#F5F6F7"); // bg-deep: clean PCB
        style.replace("#14181C", "#FFFFFF"); // bg-elevated: white solder mask
        style.replace("#1C2229", "#ECEEF0"); // bg-hover
        style.replace("#E8EBEF", "#1A1D21"); // fg-primary: dark silkscreen
        style.replace("#7A848E", "#5A636B"); // fg-muted
        style.replace("#4A525A", "#9AA1A8"); // fg-dim
        style.replace("#2A3038", "#D8DCE0"); // border-subtle
        style.replace("#3A4A5A", "#C9D4E0"); // selection
        style.replace("#C87A3E", "#A05E2E"); // accent-copper: darker for contrast
        style.replace("#9A5E2E", "#7A4A22"); // copper pressed/active
        style.replace("#17120E", "#FFFFFF"); // text on copper buttons
    }
    return style;
}

void MainWindow::applyTheme(const QString& theme) {
    // "system" resolves to dark (DESIGN_PLAN: dark-theme native)
    const QString resolved =
            theme.compare("light", Qt::CaseInsensitive) == 0 ? "light" : "dark";
    qApp->setProperty("theme", resolved);
    qApp->setStyleSheet(loadStylesheet(resolved));
    m_editorManager->applySettingsToAll(Config::instance().editorSettings());
}

void MainWindow::applySettingsToComponents() {
    // Build system configuration
    Config::BuildSettings bs = Config::instance().buildSettings();
    m_buildManager->setToolchain(bs.cmakePath, bs.ninjaPath, bs.armGccPath);
    if (!bs.picoSdkPath.isEmpty()) {
        m_buildManager->setPicoSdkPath(bs.picoSdkPath);
    }
    m_buildManager->setBuildJobs(bs.buildJobs);
    m_buildManager->setBuildType(bs.buildType);
    m_buildManager->setVerbose(bs.verboseBuild);

    applyTheme(Config::instance().uiSettings().theme);

    QStringList missing;
    for (const auto& item : BuildManager::checkEnvironment(
             bs.picoSdkPath, bs.armGccPath, bs.cmakePath, bs.ninjaPath)) {
        if (!item.ok) {
            missing << QString("%1 — %2").arg(item.name, item.detail);
        }
    }
    m_welcomeView->setEnvironmentWarnings(missing);

    // UI chrome
    applySettingsToUI();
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

void MainWindow::ensureFlightSim() {
    if (m_physicsEngine) return;

    m_physicsEngine = new physics::PhysicsEngine(this);
    physics::QuadcopterParams params;
    physics::ImuNoiseParams imuParams;
    m_physicsEngine->initialize(params, imuParams);
    m_mavlinkInterface = new simulation::MavlinkInterface(this);
    m_firmwareInterface = new simulation::FirmwareInterface(
            m_physicsEngine, m_mavlinkInterface, this);
}

void MainWindow::showFlightMonitor() {
    ensureFlightSim();
    if (!m_flightMonitor) {
        m_flightMonitor = new simulation::VisualizationWindow(
                m_physicsEngine, m_mavlinkInterface, this);
        m_flightMonitor->setWindowFlag(Qt::Window);
        m_flightMonitor->setFirmwareMode(m_quadLoopEnabled);
    }
    m_flightMonitor->show();
    m_flightMonitor->raise();
}

void MainWindow::toggleQuadLoop(bool checked) {
    if (checked) {
        // The example PID sim and the user-firmware loop both drive the
        // physics - never both at once
        if (m_actions.flightSimRun->isChecked()) {
            m_actions.flightSimRun->trigger();
        }
        ensureFlightSim();
        if (!m_emulatorBridge) {
            m_emulatorBridge = new simulation::EmulatorBridge(
                    m_emulator.get(), m_physicsEngine, this);
        }
        m_quadLoopEnabled = true;
        m_emulatorBridge->updateImu(); // seed sensor registers before first slice
        m_statusLabel->setText(tr("Quadcopter loop active - MPU6050, PWM and DShot600 linked to flight physics"));
    } else {
        m_quadLoopEnabled = false;
        m_statusLabel->setText(tr("Quadcopter loop disabled"));
    }
    if (m_flightMonitor) {
        m_flightMonitor->setFirmwareMode(m_quadLoopEnabled);
    }
}

void MainWindow::formatDocument() {
    auto* editorWidget = qobject_cast<EditorWidget*>(m_editorTabs->currentWidget());
    if (!editorWidget) {
        m_statusLabel->setText(tr("No active editor to format"));
        return;
    }
    if (editorWidget->formatDocument()) {
        m_statusLabel->setText(tr("Document formatted with clang-format"));
    } else {
        m_statusLabel->setText(tr("clang-format not found - install it to enable formatting"));
    }
}

void MainWindow::applyWindPreset(QAction* action) {
    ensureFlightSim();
    const float speed = float(action->data().toDouble());
    m_physicsEngine->setWind(QVector3D(speed, 0, 0));
    m_statusLabel->setText(speed > 0.0f
            ? tr("Wind disturbance: %1 m/s").arg(speed)
            : tr("Wind disturbance off"));
}

void MainWindow::applyMotorFailure(QAction* action) {
    ensureFlightSim();
    const int motor = action->data().toInt();
    m_physicsEngine->clearMotorFailures();
    if (motor >= 0 && motor < 4) {
        m_physicsEngine->setMotorFailure(motor, true);
        m_statusLabel->setText(tr("Motor %1 failure injected").arg(motor + 1));
    } else {
        m_statusLabel->setText(tr("Motor failure cleared"));
    }
}

void MainWindow::applyBatteryPreset(QAction* action) {
    ensureFlightSim();
    const double volts = action->data().toDouble();
    m_physicsEngine->setBatteryVoltage(volts > 0.0 ? volts : -1.0);
    m_statusLabel->setText(volts > 0.0
            ? tr("Battery fixed at %1 V").arg(volts)
            : tr("Battery model restored"));
}

void MainWindow::resetWithRandomTilt() {
    ensureFlightSim();
    m_physicsEngine->reset();
    physics::State state;
    auto* rng = QRandomGenerator::global();
    state.orientation = QQuaternion::fromEulerAngles(
            float(rng->generateDouble() * 40.0 - 20.0),
            float(rng->generateDouble() * 40.0 - 20.0), 0.0f);
    m_physicsEngine->setInitialState(state);
    m_statusLabel->setText(tr("Flight sim reset with a random tilt"));
}

void MainWindow::toggleFlightSim(bool checked) {
    if (checked && m_actions.flightSimLink->isChecked()) {
        m_actions.flightSimLink->trigger();
    }
    ensureFlightSim();
    if (checked) {
        m_firmwareInterface->setTimeScale(m_simSpeed);
        m_firmwareInterface->setFlightMode(
                simulation::FirmwareInterface::FlightMode::STABILIZE);
        m_firmwareInterface->setTargetAttitude(0.0f, 0.0f, 0.0f);
        m_firmwareInterface->setThrottle(0.55f);
        m_firmwareInterface->setArmed(true);
        m_firmwareInterface->start();
        m_flightSimRunning = true;
        m_statusLabel->setText(tr("Example flight simulation running (built-in PID controller)"));
    } else {
        m_firmwareInterface->stop();
        m_flightSimRunning = false;
        m_statusLabel->setText(tr("Example flight simulation stopped"));
    }
}

void MainWindow::resetFlightSim() {
    if (!m_physicsEngine) return;
    const bool wasRunning = m_flightSimRunning;
    if (wasRunning) {
        m_actions.flightSimRun->trigger(); // stop
    }
    m_physicsEngine->reset();
    if (wasRunning) {
        m_actions.flightSimRun->trigger(); // restart
    }
}

void MainWindow::setSimSpeed(QAction* action) {
    if (!action) return;
    m_simSpeed = action->data().toDouble();
    if (m_firmwareInterface) {
        m_firmwareInterface->setTimeScale(m_simSpeed);
    }
    m_statusLabel->setText(tr("Simulation speed: %1x").arg(m_simSpeed));
}

void MainWindow::toggleGdbServer(bool checked) {
    if (!m_emulator) return;

    constexpr quint16 kGdbPort = 3333;

    if (!checked) {
        m_emulator->stopRspServer();
        m_debuggerView->setServerStatus(tr("GDB server: stopped"));
        m_debuggerView->log(tr("GDB server stopped"));
        return;
    }

    m_emulator->startRspServer(kGdbPort);
    if (!m_emulator->isRspServerRunning()) {
        m_debuggerView->setServerStatus(tr("GDB server: failed to start"));
        m_debuggerView->log(tr("GDB server failed to start on port %1").arg(kGdbPort));
        m_actions.debugGdbServer->setChecked(false);
        return;
    }

    m_debuggerView->setServerStatus(tr("GDB server: listening on :%1").arg(kGdbPort));
    m_debuggerView->log(tr("GDB server listening on port %1 - attach with: gdb-multiarch -ex \"target remote :%1\"")
                            .arg(kGdbPort));

    if (!m_rspSignalsConnected) {
        if (auto* rsp = m_emulator->rspServer()) {
            connect(rsp, &RspServer::clientConnected, this, [this]() {
                m_debuggerView->setServerStatus(tr("GDB server: gdb client connected"));
                m_debuggerView->log(tr("GDB client connected"));
            });
            connect(rsp, &RspServer::clientDisconnected, this, [this]() {
                m_debuggerView->setServerStatus(m_emulator->isRspServerRunning()
                        ? tr("GDB server: listening (client detached)")
                        : tr("GDB server: stopped"));
                m_debuggerView->log(tr("GDB client disconnected"));
            });
            connect(rsp, &RspServer::errorOccurred, this, [this](const QString& error) {
                m_debuggerView->log(tr("GDB server error: %1").arg(error));
            });
            m_rspSignalsConnected = true;
        }
    }
}

void MainWindow::updateActions() {
    bool hasProject = m_projectManager->hasProject();
    bool hasEditor = m_editorManager->currentEditor() != nullptr;
    bool isBuilding = m_buildManager->isBuilding();

    m_actions.saveProject->setEnabled(hasProject);
    m_actions.closeProject->setEnabled(hasProject);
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
    m_actions.formatDocument->setEnabled(hasEditor);

    m_actions.configure->setEnabled(hasProject && !isBuilding);
    m_actions.build->setEnabled(hasProject && !isBuilding);
    m_actions.rebuild->setEnabled(hasProject && !isBuilding);
    m_actions.clean->setEnabled(hasProject && !isBuilding);
    m_actions.cancelBuild->setEnabled(isBuilding);
    m_actions.cancelBuild->setVisible(isBuilding);

    m_actions.debugGdbServer->setChecked(m_emulator && m_emulator->isRspServerRunning());

    // Flash actions need project and artifacts
    bool hasArtifacts = hasProject && m_projectManager->currentProject() &&
                       !m_buildManager->findUf2File(m_projectManager->currentProject()->activeBuildTarget()).isEmpty();
    m_actions.flashUf2->setEnabled(hasArtifacts && !isBuilding);
    m_actions.flashPicotool->setEnabled(hasProject && !isBuilding);
    m_actions.verifyFlash->setEnabled(hasProject && !isBuilding);
    m_actions.listDevices->setEnabled(!isBuilding);

    // Emulation actions
    bool emuRunning = m_emulator && m_emulator->state() == Emulator::State::Running;
    bool emuPaused = m_emulator && m_emulator->state() == Emulator::State::Paused;
    m_actions.emulateRun->setEnabled(hasProject && !isBuilding && !emuRunning);
    m_actions.emulatePause->setEnabled(emuRunning || emuPaused);
    m_actions.emulatePause->setVisible(emuRunning || emuPaused);
    m_actions.emulatePause->setText(emuPaused ? "Resume" : "Pause");
    m_actions.emulateStop->setEnabled(emuRunning || emuPaused);
    m_actions.emulateStop->setVisible(emuRunning || emuPaused);
    m_actions.emulateReset->setEnabled(hasProject && !isBuilding && !emuRunning);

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
    m_editorTabs->setTabToolTip(index, editor->filePath());
    toggleWelcomeView(false);
    connect(editor, &Editor::cursorPositionChanged, this, [this, editor](int line, int column) {
        if (m_editorManager->currentEditor() == editor) {
            m_cursorPositionLabel->setText(QString("Ln %1, Col %2").arg(line).arg(column));
        }
    });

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
    if (m_editorTabs->count() == 0) {
        toggleWelcomeView(!m_projectManager->hasProject() || m_actions.showWelcomeView->isChecked());
    }
}

void MainWindow::updateRecentProjectsMenu() {
    QStringList recent = m_projectManager->recentProjects();
    m_welcomeView->setRecentProjects(recent);
    m_recentProjectsMenu->setEnabled(!recent.isEmpty());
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
    // Project wizard with template selection
    ProjectWizard wizard(this);
    wizard.setProjectManager(m_projectManager.get());
    if (wizard.exec() != QDialog::Accepted) return;

    if (m_projectManager->hasProject()) {
        Project* project = m_projectManager->currentProject();
        QString name = project ? project->metadata().displayName : QString("project");
        m_statusLabel->setText(QString("Project created: %1").arg(name));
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
        m_projectManager->hasProject() ? m_projectManager->currentProject()->projectDir() : Paths::projectsDir(),
        "Project Files (*.c *.h *.cpp *.hpp *.cmake *.txt *.md);;All Files (*)");
    if (file.isEmpty()) return;

    Editor* editor = m_editorManager->openFile(file);
    if (!editor) {
        QMessageBox::warning(this, "Error", "Failed to open file: " + file);
    } else {
        toggleWelcomeView(false);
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

void MainWindow::runEmulation() {
    if (!m_projectManager->hasProject()) {
        QMessageBox::information(this, "Emulation", "Open a project first.");
        return;
    }

    Project* project = m_projectManager->currentProject();
    QString target = project->activeBuildTarget();
    QString elfPath = m_buildManager->findElfFile(target);
    if (elfPath.isEmpty()) {
        QMessageBox::information(this, "Emulation",
            QString("No firmware ELF found for target '%1'.\nBuild the project first.").arg(target));
        return;
    }

    m_outputConsole->appendOutput("Loading firmware: " + elfPath, false);
    if (!m_emulator->loadFirmware(elfPath)) {
        m_outputConsole->appendOutput("Failed to load firmware: " + m_emulator->lastError(), true);
        return;
    }

    m_peripheralViewDock->show();
    m_peripheralViewDock->raise();

    m_emulator->start();
    m_emulationTimer->start();
    m_peripheralView->startLiveUpdates();
    m_statusLabel->setText("Emulation running");
    updateActions();
}

void MainWindow::pauseEmulation() {
    if (!m_emulator) return;

    if (m_emulator->state() == Emulator::State::Running) {
        m_emulator->pause();
        m_emulationTimer->stop();
        m_peripheralView->stopLiveUpdates();
    } else if (m_emulator->state() == Emulator::State::Paused) {
        m_emulator->resume();
        m_emulationTimer->start();
        m_peripheralView->startLiveUpdates();
    }
    updateActions();
}

void MainWindow::stopEmulation() {
    if (!m_emulator) return;

    m_emulationTimer->stop();
    m_peripheralView->stopLiveUpdates();
    if (m_emulator->state() != Emulator::State::Stopped) {
        m_emulator->stop();
        m_statusLabel->setText("Emulation stopped");
    }
    updateActions();
}

void MainWindow::resetEmulation() {
    if (!m_emulator) return;

    m_emulationTimer->stop();
    m_peripheralView->stopLiveUpdates();

    // Loading an ELF resets the peripherals and restores its entry point.
    const Project* project = m_projectManager->currentProject();
    const QString elfPath = project ? m_buildManager->findElfFile(project->activeBuildTarget()) : QString();
    if (elfPath.isEmpty() || !m_emulator->loadFirmware(elfPath)) {
        m_emulator->reset();
    }
    if (m_quadLoopEnabled) resetFlightSim();
    m_peripheralView->refresh();
    m_statusLabel->setText("Emulation reset");
    updateActions();
}

void MainWindow::onEmulationTick() {
    if (!m_emulator || m_emulator->state() != Emulator::State::Running) return;

    if (m_quadLoopEnabled && m_emulatorBridge) {
        // ponytail: bound the interpreter work on the GUI thread. If the
        // scheduler moves off-thread, it can target wall-clock speed.
        constexpr uint32_t cyclesPerTick = Emulator::ClockFrequencyHz / 500;
        m_emulatorBridge->step(static_cast<uint32_t>(cyclesPerTick * m_simSpeed));
    } else {
        m_emulator->run(static_cast<uint32_t>(20000 * m_simSpeed));
    }
    if (m_emulator->state() == Emulator::State::Error) {
        m_emulationTimer->stop();
        m_peripheralView->stopLiveUpdates();
        m_outputConsole->appendOutput("Emulation halted: " + m_emulator->lastError(), true);
        updateActions();
    }
}

void MainWindow::toggleWelcomeView(bool checked) {
    if (checked) {
        m_centralStack->setCurrentWidget(m_welcomeView);
    } else {
        m_centralStack->setCurrentWidget(m_editorTabs->count() > 0
                                       ? static_cast<QWidget*>(m_editorTabs) : m_emptyEditor);
    }
    const QSignalBlocker blocker(m_actions.showWelcomeView);
    m_actions.showWelcomeView->setChecked(checked);
}

void MainWindow::showSettings() {
    SettingsDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        // Push the settings into the live components
        applySettingsToComponents();
        m_statusLabel->setText("Settings applied");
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
    stopEmulation();
    m_buildManager->setBuildDirectory(project->buildDir());
    toggleWelcomeView(false);
    m_projectExplorer->setProject(project);
    m_projectExplorerStack->setCurrentWidget(m_projectExplorer);
    updateActions();
    m_statusLabel->setText(QString("Project loaded: %1").arg(project->metadata().displayName));
}

void MainWindow::onProjectClosed() {
    stopEmulation();
    m_buildManager->setBuildDirectory({});
    if (m_quadLoopEnabled) {
        resetFlightSim();
    }
    m_projectExplorer->setProject(nullptr);
    m_projectExplorerStack->setCurrentIndex(0);
    toggleWelcomeView(true);
    updateActions();
    m_statusLabel->setText("No project open");
}

void MainWindow::onBuildStarted(BuildManager::BuildAction action) {
    m_problemsPanel->clearProblems();
    m_outputConsoleDock->show();
    m_outputConsoleDock->raise();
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
        if (m_problemsPanel->errorCount() > 0) {
            m_problemsPanelDock->show();
            m_problemsPanelDock->raise();
        }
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

QString MainWindow::resolveSourcePath(const QString& file) const {
    if (file.isEmpty()) return QString();

    QFileInfo direct(file);
    if (direct.isAbsolute() && direct.exists()) {
        return direct.absoluteFilePath();
    }

    if (m_projectManager->hasProject()) {
        QString projectDir = m_projectManager->currentProject()->projectDir();

        // Build paths are often relative to the build or project directory
        QFileInfo inProject(projectDir + "/" + file);
        if (inProject.exists()) {
            return inProject.absoluteFilePath();
        }

        // Fall back to locating the file by name in the project tree
        QDirIterator it(projectDir, {QFileInfo(file).fileName()},
                        QDir::Files, QDirIterator::Subdirectories);
        if (it.hasNext()) {
            return it.next();
        }
    }

    return QString();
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
    stopEmulation();
    Config::instance().sync();
    event->accept();
}

} // namespace picolab
