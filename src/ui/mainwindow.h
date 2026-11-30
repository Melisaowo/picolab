#pragma once

#include <QMainWindow>
#include <QDockWidget>
#include <QTabWidget>
#include <QStackedWidget>
#include <QToolBar>
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QActionGroup>
#include <QProgressBar>
#include <QLabel>
#include <QApplication>
#include <QTimer>
#include <memory>
#include "buildmanager.h"

namespace picolab {

class EditorManager;
class ProjectManager;
class ProjectExplorer;
class OutputConsole;
class ProblemsPanel;
class WelcomeView;
class SettingsDialog;
class SerialMonitor;
class PeripheralView;
class DebuggerView;
class Editor;
class Emulator;
namespace physics {
class PhysicsEngine;
}
namespace simulation {
class MavlinkInterface;
class FirmwareInterface;
class VisualizationWindow;
class EmulatorBridge;
}

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // Initialize subsystems
    void initialize();

    // Theme support (DESIGN_PLAN: dark native, light secondary). The light
    // theme is the same stylesheet with the palette substituted.
    static QString loadStylesheet(const QString& theme);
    void applyTheme(const QString& theme);

    // Access to managers
    EditorManager* editorManager() const;
    ProjectManager* projectManager() const;
    BuildManager* buildManager() const;

    // UI components
    ProjectExplorer* projectExplorer() const;
    OutputConsole* outputConsole() const;
    ProblemsPanel* problemsPanel() const;

public slots:
    // File actions
    void newProject();
    void openProject();
    void saveProject();
    void closeProject();
    void newFile();
    void openFile();
    void saveFile();
    void saveFileAs();
    void closeFile();

    // Edit actions
    void undo();
    void redo();
    void cut();
    void copy();
    void paste();
    void find();
    void replace();

    // Build actions
    void configureProject();
    void buildProject();
    void cleanProject();
    void rebuildProject();
    void cancelBuild();

    // Flash/Upload actions
    void flashUf2();
    void flashPicotool();
    void verifyFlash();
    void listDevices();

    // View actions
    void toggleProjectExplorer(bool checked);
    void toggleOutputConsole(bool checked);
    void toggleProblemsPanel(bool checked);
    void toggleWelcomeView(bool checked);

    // Emulation (Emulate menu)
    void runEmulation();
    void pauseEmulation();
    void stopEmulation();
    void resetEmulation();

    // Debug (Debug menu)
    void toggleGdbServer(bool checked);

    // Example quadcopter flight simulation (Emulate menu)
    void showFlightMonitor();
    void toggleFlightSim(bool checked);
    void resetFlightSim();
    void setSimSpeed(QAction* action);
    void ensureFlightSim();
    void toggleQuadLoop(bool checked);
    void applyWindPreset(QAction* action);
    void applyMotorFailure(QAction* action);
    void applyBatteryPreset(QAction* action);
    void resetWithRandomTilt();

    // Tools
    void showSettings();
    void showAbout();

    // Recent projects
    void openRecentProject(const QString& path);

signals:
    void projectOpened(const QString& path);
    void projectClosed();
    void buildRequested(picolab::BuildManager::BuildAction action);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    // Internal handlers
    void applySettingsToUI();
    void applySettingsToComponents();
    void onEmulationTick();
    void addEditorTab(Editor* editor);
    void removeEditorTab(Editor* editor);
    void updateRecentProjectsMenu();
    void onProjectOpened(Project* project);
    void onProjectClosed();
    void onBuildStarted(BuildManager::BuildAction action);
    void onBuildProgress(const QString& message, int percent);
    void onBuildFinished(const BuildManager::BuildResult& result);

private:
    void setupActions();
    void setupMenus();
    void setupToolbars();
    void setupDockWidgets();
    void setupStatusBar();
    void setupConnections();
    void restoreSettings();
    void saveSettings();

    void updateWindowTitle();
    void updateActions();
    void formatDocument();
    QString resolveSourcePath(const QString& file) const;

    // Managers
    std::unique_ptr<EditorManager> m_editorManager;
    std::unique_ptr<ProjectManager> m_projectManager;
    std::unique_ptr<BuildManager> m_buildManager;
    std::unique_ptr<Emulator> m_emulator;

    // UI Components
    ProjectExplorer* m_projectExplorer = nullptr;
    OutputConsole* m_outputConsole = nullptr;
    ProblemsPanel* m_problemsPanel = nullptr;
    WelcomeView* m_welcomeView = nullptr;
    SerialMonitor* m_serialMonitor = nullptr;
    PeripheralView* m_peripheralView = nullptr;
    DebuggerView* m_debuggerView = nullptr;

    // Central widget (tabbed editors)
    QTabWidget* m_editorTabs = nullptr;
    QStackedWidget* m_centralStack = nullptr;

    // Emulation
    QTimer* m_emulationTimer = nullptr;
    bool m_rspSignalsConnected = false;

    // Example flight simulation
    physics::PhysicsEngine* m_physicsEngine = nullptr;
    simulation::MavlinkInterface* m_mavlinkInterface = nullptr;
    simulation::FirmwareInterface* m_firmwareInterface = nullptr;
    simulation::VisualizationWindow* m_flightMonitor = nullptr;
    simulation::EmulatorBridge* m_emulatorBridge = nullptr;
    bool m_flightSimRunning = false;
    bool m_quadLoopEnabled = false;
    double m_simSpeed = 1.0;

    // Dock widgets
    QDockWidget* m_projectExplorerDock = nullptr;
    QDockWidget* m_outputConsoleDock = nullptr;
    QDockWidget* m_problemsPanelDock = nullptr;
    QDockWidget* m_serialMonitorDock = nullptr;
    QDockWidget* m_peripheralViewDock = nullptr;
    QDockWidget* m_debuggerViewDock = nullptr;

    // Actions
    struct Actions {
        // File
        QAction* newProject = nullptr;
        QAction* openProject = nullptr;
        QAction* saveProject = nullptr;
        QAction* closeProject = nullptr;
        QAction* newFile = nullptr;
        QAction* openFile = nullptr;
        QAction* saveFile = nullptr;
        QAction* saveFileAs = nullptr;
        QAction* closeFile = nullptr;
        QAction* exit = nullptr;

        // Edit
        QAction* undo = nullptr;
        QAction* redo = nullptr;
        QAction* cut = nullptr;
        QAction* copy = nullptr;
        QAction* paste = nullptr;
        QAction* find = nullptr;
        QAction* formatDocument = nullptr;
        QAction* replace = nullptr;

        // Build
        QAction* configure = nullptr;
        QAction* build = nullptr;
        QAction* clean = nullptr;
        QAction* rebuild = nullptr;
        QAction* cancelBuild = nullptr;

        // Flash/Upload
        QAction* flashUf2 = nullptr;
        QAction* flashPicotool = nullptr;
        QAction* verifyFlash = nullptr;
        QAction* listDevices = nullptr;

        // View
        QAction* showProjectExplorer = nullptr;
        QAction* showOutputConsole = nullptr;
        QAction* showProblemsPanel = nullptr;
        QAction* showWelcomeView = nullptr;

        // Emulation
        QAction* emulateRun = nullptr;
        QAction* emulatePause = nullptr;
        QAction* emulateStop = nullptr;
        QAction* emulateReset = nullptr;

        // Debug
        QAction* debugGdbServer = nullptr;

        // Example flight simulation
        QAction* flightMonitor = nullptr;
        QAction* flightSimRun = nullptr;
        QAction* flightSimReset = nullptr;
        QAction* flightSimLink = nullptr;
        QAction* simSpeedActions[4] = {nullptr};

        // Tools
        QAction* settings = nullptr;
        QAction* about = nullptr;
        QAction* aboutQt = nullptr;

        // Recent projects
        QAction* recentProjects[10] = {nullptr};
    } m_actions;

    // Menus
    QMenu* m_fileMenu = nullptr;
    QMenu* m_editMenu = nullptr;
    QMenu* m_buildMenu = nullptr;
    QMenu* m_emulateMenu = nullptr;
    QMenu* m_debugMenu = nullptr;
    QMenu* m_viewMenu = nullptr;
    QMenu* m_toolsMenu = nullptr;
    QMenu* m_helpMenu = nullptr;
    QMenu* m_recentProjectsMenu = nullptr;

    // Toolbars
    QToolBar* m_fileToolbar = nullptr;
    QToolBar* m_editToolbar = nullptr;
    QToolBar* m_buildToolbar = nullptr;
    QToolBar* m_viewToolbar = nullptr;

    // Status bar
    QLabel* m_statusLabel = nullptr;
    QLabel* m_cursorPositionLabel = nullptr;
    QLabel* m_buildStatusLabel = nullptr;
    QProgressBar* m_buildProgressBar = nullptr;
};

} // namespace picolab