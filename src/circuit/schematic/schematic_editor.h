#pragma once

#include <QMainWindow>
#include <QMap>
#include <QAction>
#include <QToolBar>
#include <QDockWidget>
#include <QTreeWidget>
#include <QSplitter>

#include "schematic_scene.h"
#include "schematic_view.h"
#include "circuit.h"
#include "components/mcu.h"
#include "analyzer/dc_analysis.h"
#include "analyzer/transient_analysis.h"
#include "analyzer/drc_checker.h"

namespace picolab {

class PropertyEditor;
class ComponentPalette;

class SchematicEditor : public QMainWindow {
    Q_OBJECT

public:
    explicit SchematicEditor(QWidget* parent = nullptr);
    ~SchematicEditor() override;

    // Circuit management
    void setCircuit(Circuit* circuit);
    Circuit* circuit() const { return m_scene->circuit(); }
    Circuit* createNewCircuit();
    bool loadCircuit(const QString& filePath);
    bool saveCircuit(const QString& filePath);
    QString currentFilePath() const { return m_currentFilePath; }
    void setCurrentFilePath(const QString& path);

    // Analysis
    DCAnalysis::Result runDCAnalysis();
    TransientAnalysis::Result runTransientAnalysis(const TransientAnalysis::Options& options);
    QVector<DRCChecker::Violation> runDRC();

    // UI state
    void setMode(SchematicScene::Mode mode);
    SchematicScene::Mode mode() const;

    // Component palette
    ComponentPalette* componentPalette() const { return m_palette; }

    // Property editor
    PropertyEditor* propertyEditor() const { return m_propertyEditor; }

    // Schematic view
    SchematicView* schematicView() const { return m_view; }

    // MCU firmware
    void setMCUFirmwarePath(const QString& path);
    QString mcuFirmwarePath() const;

signals:
    void circuitChanged();
    void filePathChanged(const QString& path);
    void analysisCompleted(const DCAnalysis::Result& result);
    void transientCompleted(const TransientAnalysis::Result& result);
    void drcCompleted(const QVector<DRCChecker::Violation>& violations);
    void statusMessage(const QString& message, int timeout = 0);

public slots:
    void onNewCircuit();
    void onOpenCircuit();
    void onSaveCircuit();
    void onSaveCircuitAs();
    void onUndo();
    void onRedo();
    void onDeleteSelected();
    void onCopy();
    void onPaste();
    void onRunDCAnalysis();
    void onRunTransientAnalysis();
    void onRunDRC();
    void onZoomIn();
    void onZoomOut();
    void onZoomFit();
    void onZoomReset();
    void onModeChanged(SchematicScene::Mode mode);
    void onSelectionChanged();
    void onValidationChanged(const QVector<DRCChecker::Violation>& violations);
    void onComponentDoubleClicked(Component* component);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void setupUI();
    void setupActions();
    void setupToolBars();
    void setupDocks();
    void setupConnections();
    void updateWindowTitle();
    void updateActions();
    void showDCAnalysisResults(const DCAnalysis::Result& result);
    void showTransientResults(const TransientAnalysis::Result& result);
    void showDRCResults(const QVector<DRCChecker::Violation>& violations);
    bool maybeSave();

    // Core components
    SchematicScene* m_scene = nullptr;
    SchematicView* m_view = nullptr;
    Circuit* m_circuit = nullptr;
    QString m_currentFilePath;
    bool m_modified = false;

    // UI
    QToolBar* m_mainToolBar = nullptr;
    QToolBar* m_modeToolBar = nullptr;
    QDockWidget* m_paletteDock = nullptr;
    QDockWidget* m_propertyDock = nullptr;
    QDockWidget* m_resultsDock = nullptr;
    QDockWidget* m_drcDock = nullptr;
    ComponentPalette* m_palette = nullptr;
    PropertyEditor* m_propertyEditor = nullptr;
    QTreeWidget* m_resultsTree = nullptr;
    QTreeWidget* m_drcTree = nullptr;

    // Actions
    QAction* m_actionNew = nullptr;
    QAction* m_actionOpen = nullptr;
    QAction* m_actionSave = nullptr;
    QAction* m_actionSaveAs = nullptr;
    QAction* m_actionUndo = nullptr;
    QAction* m_actionRedo = nullptr;
    QAction* m_actionDelete = nullptr;
    QAction* m_actionCopy = nullptr;
    QAction* m_actionPaste = nullptr;
    QAction* m_actionDCAnalysis = nullptr;
    QAction* m_actionTransientAnalysis = nullptr;
    QAction* m_actionDRC = nullptr;
    QAction* m_actionZoomIn = nullptr;
    QAction* m_actionZoomOut = nullptr;
    QAction* m_actionZoomFit = nullptr;
    QAction* m_actionZoomReset = nullptr;
    QActionGroup* m_modeActionGroup = nullptr;
    QMap<SchematicScene::Mode, QAction*> m_modeActions;

    // MCU firmware
    QString m_mcuFirmwarePath;
};

} // namespace picolab