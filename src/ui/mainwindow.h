#pragma once

#include <QMainWindow>
#include <QDockWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QActionGroup>
#include <QProgressBar>
#include <QLabel>
#include <QApplication>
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
class Editor;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    // Initialize subsystems
    void initialize();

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

    // Managers
    std::unique_ptr<EditorManager> m_editorManager;
    std::unique_ptr<ProjectManager> m_projectManager;
    std::unique_ptr<BuildManager> m_buildManager;

    // UI Components
    ProjectExplorer* m_projectExplorer = nullptr;
    OutputConsole* m_outputConsole = nullptr;
    ProblemsPanel* m_problemsPanel = nullptr;
    WelcomeView* m_welcomeView = nullptr;

    // Central widget (tabbed editors)
    QTabWidget* m_editorTabs = nullptr;

    // Dock widgets
    QDockWidget* m_projectExplorerDock = nullptr;
    QDockWidget* m_outputConsoleDock = nullptr;
    QDockWidget* m_problemsPanelDock = nullptr;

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