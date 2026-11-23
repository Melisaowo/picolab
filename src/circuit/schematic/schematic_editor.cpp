#include "schematic_editor.h"
#include "schematic_scene.h"
#include "schematic_view.h"
#include "component_palette.h"
#include "property_editor.h"
#include "circuit.h"
#include "component.h"
#include "wire.h"
#include "components/resistor.h"
#include "components/capacitor.h"
#include "components/inductor.h"
#include "components/voltage_source.h"
#include "components/current_source.h"
#include "components/ground.h"
#include "components/mcu.h"
#include "analyzer/dc_analysis.h"
#include "analyzer/transient_analysis.h"
#include "analyzer/drc_checker.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QToolBar>
#include <QDockWidget>
#include <QFileDialog>
#include <QMessageBox>
#include <QInputDialog>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QActionGroup>
#include <QSettings>
#include <QCloseEvent>
#include <QDebug>
#include <QStandardPaths>
#include <QFileInfo>
#include <QHeaderView>
#include <QApplication>
#include <QClipboard>

namespace picolab {

SchematicEditor::SchematicEditor(QWidget* parent)
    : QMainWindow(parent)
{
    setupUI();
    setupActions();
    setupToolBars();
    setupDocks();
    setupConnections();

    // Create a new circuit by default
    createNewCircuit();

    // Restore settings
    QSettings settings;
    restoreGeometry(settings.value("SchematicEditor/geometry").toByteArray());
    restoreState(settings.value("SchematicEditor/windowState").toByteArray());
}

SchematicEditor::~SchematicEditor() {
    QSettings settings;
    settings.setValue("SchematicEditor/geometry", saveGeometry());
    settings.setValue("SchematicEditor/windowState", saveState());
}

void SchematicEditor::setupUI() {
    // Create scene and view
    m_scene = new SchematicScene(this);
    m_view = new SchematicView(m_scene, this);

    // Set circuit
    m_circuit = new Circuit(this);
    m_scene->setCircuit(m_circuit);

    setCentralWidget(m_view);
}

void SchematicEditor::setupActions() {
    // File actions
    m_actionNew = new QAction(QIcon::fromTheme("document-new"), "New", this);
    m_actionNew->setShortcut(QKeySequence::New);
    m_actionNew->setStatusTip("Create a new circuit");

    m_actionOpen = new QAction(QIcon::fromTheme("document-open"), "Open...", this);
    m_actionOpen->setShortcut(QKeySequence::Open);
    m_actionOpen->setStatusTip("Open an existing circuit");

    m_actionSave = new QAction(QIcon::fromTheme("document-save"), "Save", this);
    m_actionSave->setShortcut(QKeySequence::Save);
    m_actionSave->setStatusTip("Save the current circuit");

    m_actionSaveAs = new QAction(QIcon::fromTheme("document-save-as"), "Save As...", this);
    m_actionSaveAs->setShortcut(QKeySequence::SaveAs);
    m_actionSaveAs->setStatusTip("Save the circuit with a new name");

    // Edit actions
    m_actionUndo = new QAction(QIcon::fromTheme("edit-undo"), "Undo", this);
    m_actionUndo->setShortcut(QKeySequence::Undo);

    m_actionRedo = new QAction(QIcon::fromTheme("edit-redo"), "Redo", this);
    m_actionRedo->setShortcut(QKeySequence::Redo);

    m_actionDelete = new QAction(QIcon::fromTheme("edit-delete"), "Delete", this);
    m_actionDelete->setShortcut(QKeySequence::Delete);

    m_actionCopy = new QAction(QIcon::fromTheme("edit-copy"), "Copy", this);
    m_actionCopy->setShortcut(QKeySequence::Copy);

    m_actionPaste = new QAction(QIcon::fromTheme("edit-paste"), "Paste", this);
    m_actionPaste->setShortcut(QKeySequence::Paste);

    // Analysis actions
    m_actionDCAnalysis = new QAction(QIcon::fromTheme("view-statistics"), "DC Analysis", this);
    m_actionDCAnalysis->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_D));
    m_actionDCAnalysis->setStatusTip("Run DC operating point analysis");

    m_actionTransientAnalysis = new QAction(QIcon::fromTheme("view-statistics"), "Transient Analysis", this);
    m_actionTransientAnalysis->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_T));
    m_actionTransientAnalysis->setStatusTip("Run transient simulation");

    m_actionDRC = new QAction(QIcon::fromTheme("dialog-warning"), "Design Rule Check", this);
    m_actionDRC->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_R));
    m_actionDRC->setStatusTip("Run design rule check");

    // View actions
    m_actionZoomIn = new QAction(QIcon::fromTheme("zoom-in"), "Zoom In", this);
    m_actionZoomIn->setShortcut(QKeySequence::ZoomIn);

    m_actionZoomOut = new QAction(QIcon::fromTheme("zoom-out"), "Zoom Out", this);
    m_actionZoomOut->setShortcut(QKeySequence::ZoomOut);

    m_actionZoomFit = new QAction(QIcon::fromTheme("zoom-fit-best"), "Fit to View", this);
    m_actionZoomFit->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_0));

    m_actionZoomReset = new QAction(QIcon::fromTheme("zoom-original"), "Reset Zoom", this);
    m_actionZoomReset->setShortcut(QKeySequence(Qt::ControlModifier | Qt::Key_1));

    // Mode actions
    m_modeActionGroup = new QActionGroup(this);
    m_modeActionGroup->setExclusive(true);

    QAction* actionSelect = new QAction(QIcon::fromTheme("cursor"), "Select", this);
    actionSelect->setCheckable(true);
    actionSelect->setChecked(true);
    actionSelect->setData(static_cast<int>(SchematicScene::Mode::Select));
    m_modeActions[SchematicScene::Mode::Select] = actionSelect;
    m_modeActionGroup->addAction(actionSelect);

    QAction* actionWire = new QAction(QIcon::fromTheme("draw-line"), "Wire", this);
    actionWire->setCheckable(true);
    actionWire->setData(static_cast<int>(SchematicScene::Mode::DrawWire));
    m_modeActions[SchematicScene::Mode::DrawWire] = actionWire;
    m_modeActionGroup->addAction(actionWire);

    QAction* actionPan = new QAction(QIcon::fromTheme("move"), "Pan", this);
    actionPan->setCheckable(true);
    actionPan->setData(static_cast<int>(SchematicScene::Mode::Pan));
    m_modeActions[SchematicScene::Mode::Pan] = actionPan;
    m_modeActionGroup->addAction(actionPan);
}

void SchematicEditor::setupToolBars() {
    // Main toolbar
    m_mainToolBar = new QToolBar("Main", this);
    m_mainToolBar->setMovable(false);
    m_mainToolBar->setIconSize(QSize(24, 24));
    m_mainToolBar->addAction(m_actionNew);
    m_mainToolBar->addAction(m_actionOpen);
    m_mainToolBar->addAction(m_actionSave);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actionUndo);
    m_mainToolBar->addAction(m_actionRedo);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actionCopy);
    m_mainToolBar->addAction(m_actionPaste);
    m_mainToolBar->addAction(m_actionDelete);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actionDCAnalysis);
    m_mainToolBar->addAction(m_actionTransientAnalysis);
    m_mainToolBar->addAction(m_actionDRC);
    m_mainToolBar->addSeparator();
    m_mainToolBar->addAction(m_actionZoomIn);
    m_mainToolBar->addAction(m_actionZoomOut);
    m_mainToolBar->addAction(m_actionZoomFit);
    m_mainToolBar->addAction(m_actionZoomReset);

    // Mode toolbar
    m_modeToolBar = new QToolBar("Mode", this);
    m_modeToolBar->setMovable(false);
    m_modeToolBar->setIconSize(QSize(24, 24));
    for (auto action : m_modeActionGroup->actions()) {
        m_modeToolBar->addAction(action);
    }

    addToolBar(Qt::TopToolBarArea, m_mainToolBar);
    addToolBar(Qt::TopToolBarArea, m_modeToolBar);
}

void SchematicEditor::setupDocks() {
    // Component palette dock
    m_paletteDock = new QDockWidget("Components", this);
    m_paletteDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_palette = new ComponentPalette();
    m_paletteDock->setWidget(m_palette);
    addDockWidget(Qt::LeftDockWidgetArea, m_paletteDock);

    // Property editor dock
    m_propertyDock = new QDockWidget("Properties", this);
    m_propertyDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    m_propertyEditor = new PropertyEditor();
    m_propertyDock->setWidget(m_propertyEditor);
    addDockWidget(Qt::RightDockWidgetArea, m_propertyDock);

    // Results dock
    m_resultsDock = new QDockWidget("Analysis Results", this);
    m_resultsDock->setAllowedAreas(Qt::BottomDockWidgetArea);
    m_resultsTree = new QTreeWidget();
    m_resultsTree->setHeaderLabels({"Node/Element", "Value"});
    m_resultsTree->header()->setStretchLastSection(true);
    m_resultsDock->setWidget(m_resultsTree);
    addDockWidget(Qt::BottomDockWidgetArea, m_resultsDock);

    // DRC dock
    m_drcDock = new QDockWidget("DRC Violations", this);
    m_drcDock->setAllowedAreas(Qt::BottomDockWidgetArea);
    m_drcTree = new QTreeWidget();
    m_drcTree->setHeaderLabels({"Severity", "Rule", "Message", "Component"});
    m_drcTree->header()->setStretchLastSection(true);
    m_drcDock->setWidget(m_drcTree);
    addDockWidget(Qt::BottomDockWidgetArea, m_drcDock);

    // Tabify results and DRC
    tabifyDockWidget(m_resultsDock, m_drcDock);
    m_resultsDock->raise();
}

void SchematicEditor::setupConnections() {
    // File actions
    connect(m_actionNew, &QAction::triggered, this, &SchematicEditor::onNewCircuit);
    connect(m_actionOpen, &QAction::triggered, this, &SchematicEditor::onOpenCircuit);
    connect(m_actionSave, &QAction::triggered, this, &SchematicEditor::onSaveCircuit);
    connect(m_actionSaveAs, &QAction::triggered, this, &SchematicEditor::onSaveCircuitAs);

    // Edit actions
    connect(m_actionUndo, &QAction::triggered, this, &SchematicEditor::onUndo);
    connect(m_actionRedo, &QAction::triggered, this, &SchematicEditor::onRedo);
    connect(m_actionDelete, &QAction::triggered, this, &SchematicEditor::onDeleteSelected);
    connect(m_actionCopy, &QAction::triggered, this, &SchematicEditor::onCopy);
    connect(m_actionPaste, &QAction::triggered, this, &SchematicEditor::onPaste);

    // Analysis actions
    connect(m_actionDCAnalysis, &QAction::triggered, this, &SchematicEditor::onRunDCAnalysis);
    connect(m_actionTransientAnalysis, &QAction::triggered, this, &SchematicEditor::onRunTransientAnalysis);
    connect(m_actionDRC, &QAction::triggered, this, &SchematicEditor::onRunDRC);

    // View actions
    connect(m_actionZoomIn, &QAction::triggered, this, &SchematicEditor::onZoomIn);
    connect(m_actionZoomOut, &QAction::triggered, this, &SchematicEditor::onZoomOut);
    connect(m_actionZoomFit, &QAction::triggered, this, &SchematicEditor::onZoomFit);
    connect(m_actionZoomReset, &QAction::triggered, this, &SchematicEditor::onZoomReset);

    // Mode actions
    connect(m_modeActionGroup, &QActionGroup::triggered, this, [this](QAction* action) {
        SchematicScene::Mode mode = static_cast<SchematicScene::Mode>(action->data().toInt());
        onModeChanged(mode);
    });

    // Scene signals
    connect(m_scene, &SchematicScene::selectionChanged, this, &SchematicEditor::onSelectionChanged);
    connect(m_scene, &SchematicScene::validationChanged, this, &SchematicEditor::onValidationChanged);
    connect(m_scene, &SchematicScene::circuitModified, this, [this]() {
        m_modified = true;
        updateWindowTitle();
        updateActions();
        emit circuitChanged();
    });
    connect(m_scene, &SchematicScene::componentAdded, this, [this](Component* comp) {
        if (comp->componentType() == ComponentType::MCU && !m_mcuFirmwarePath.isEmpty()) {
            static_cast<MCU*>(comp)->setFirmwarePath(m_mcuFirmwarePath);
        }
    });

    // Palette signals
    connect(m_palette, &ComponentPalette::componentSelected, this, [this](ComponentType type) {
        m_scene->setComponentToAdd(type);
    });
    connect(m_palette, &ComponentPalette::componentDoubleClicked, this, [this](ComponentType type) {
        m_scene->setComponentToAdd(type);
        m_scene->setMode(SchematicScene::Mode::AddComponent);
    });

    // Property editor
    connect(m_propertyEditor, &PropertyEditor::propertyChanged, this, [this](const QString& name, const QVariant& value) {
        Q_UNUSED(name); Q_UNUSED(value);
        emit circuitChanged();
    });

    // View zoom
    connect(m_view, &SchematicView::zoomChanged, this, [this](qreal factor) {
        Q_UNUSED(factor);
        updateActions();
    });
}

void SchematicEditor::setCircuit(Circuit* circuit) {
    if (m_circuit == circuit) return;

    if (m_circuit) {
        m_circuit->deleteLater();
    }

    m_circuit = circuit;
    m_scene->setCircuit(m_circuit);
    m_modified = false;
    m_currentFilePath.clear();
    updateWindowTitle();
    updateActions();
    emit circuitChanged();
}

Circuit* SchematicEditor::createNewCircuit() {
    if (!maybeSave()) return nullptr;

    Circuit* circuit = new Circuit(this);
    setCircuit(circuit);
    m_currentFilePath.clear();
    m_modified = false;
    updateWindowTitle();
    emit filePathChanged(m_currentFilePath);
    return circuit;
}

bool SchematicEditor::loadCircuit(const QString& filePath) {
    if (!maybeSave()) return false;

    Circuit* circuit = new Circuit(this);
    QString error;
    if (!circuit->loadFromFile(filePath, error)) {
        circuit->deleteLater();
        QMessageBox::warning(this, "Error", QString("Failed to load circuit: %1").arg(error));
        return false;
    }

    setCircuit(circuit);
    m_currentFilePath = filePath;
    m_modified = false;
    updateWindowTitle();
    emit filePathChanged(m_currentFilePath);
    emit statusMessage(QString("Loaded: %1").arg(filePath), 3000);
    return true;
}

bool SchematicEditor::saveCircuit(const QString& filePath) {
    if (!m_circuit) return false;

    QString error;
    if (!m_circuit->saveToFile(filePath, error)) {
        QMessageBox::warning(this, "Error", QString("Cannot save file: %1").arg(error));
        return false;
    }

    m_currentFilePath = filePath;
    m_modified = false;
    updateWindowTitle();
    emit filePathChanged(m_currentFilePath);
    emit statusMessage(QString("Saved: %1").arg(filePath), 3000);
    return true;
}

void SchematicEditor::setCurrentFilePath(const QString& path) {
    m_currentFilePath = path;
    updateWindowTitle();
    emit filePathChanged(path);
}

DCAnalysis::Result SchematicEditor::runDCAnalysis() {
    if (!m_circuit) return {};

    emit statusMessage("Running DC analysis...", 0);

    DCAnalysis::Options options;
    DCAnalysis::Result result = DCAnalysis::run(m_circuit, options);

    if (result.success) {
        showDCAnalysisResults(result);
        emit analysisCompleted(result);
        emit statusMessage("DC analysis completed", 3000);
    } else {
        emit statusMessage("DC analysis failed: " + result.error, 5000);
    }

    return result;
}

TransientAnalysis::Result SchematicEditor::runTransientAnalysis(const TransientAnalysis::Options& options) {
    if (!m_circuit) return {};

    emit statusMessage("Running transient analysis...", 0);

    TransientAnalysis::Result result = TransientAnalysis::run(m_circuit, options);

    if (result.success) {
        showTransientResults(result);
        emit transientCompleted(result);
        emit statusMessage("Transient analysis completed", 3000);
    } else {
        emit statusMessage("Transient analysis failed: " + result.error, 5000);
    }

    return result;
}

QVector<DRCChecker::Violation> SchematicEditor::runDRC() {
    if (!m_circuit) return {};

    emit statusMessage("Running DRC...", 0);

    QVector<DRCChecker::Violation> violations = m_scene->validate();
    showDRCResults(violations);
    emit drcCompleted(violations);

    if (violations.isEmpty()) {
        emit statusMessage("DRC passed - no violations", 3000);
    } else {
        int errors = 0, warnings = 0;
        for (const auto& v : violations) {
            if (v.severity == DRCChecker::Severity::Error) errors++;
            else if (v.severity == DRCChecker::Severity::Warning) warnings++;
        }
        emit statusMessage(QString("DRC: %1 errors, %2 warnings").arg(errors).arg(warnings), 5000);
    }

    return violations;
}

void SchematicEditor::setMode(SchematicScene::Mode mode) {
    m_scene->setMode(mode);
    if (m_modeActions.contains(mode)) {
        m_modeActions[mode]->setChecked(true);
    }
}

SchematicScene::Mode SchematicEditor::mode() const {
    return m_scene->mode();
}

void SchematicEditor::setMCUFirmwarePath(const QString& path) {
    m_mcuFirmwarePath = path;
    // Apply to existing MCU components
    for (Component* comp : m_circuit->components()) {
        if (comp->componentType() == ComponentType::MCU) {
            static_cast<MCU*>(comp)->setFirmwarePath(path);
        }
    }
}

QString SchematicEditor::mcuFirmwarePath() const {
    return m_mcuFirmwarePath;
}

void SchematicEditor::onNewCircuit() {
    createNewCircuit();
}

void SchematicEditor::onOpenCircuit() {
    QString filePath = QFileDialog::getOpenFileName(this, "Open Circuit",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "PicoLab Circuit (*.pclab);;All Files (*)");
    if (!filePath.isEmpty()) {
        loadCircuit(filePath);
    }
}

void SchematicEditor::onSaveCircuit() {
    if (m_currentFilePath.isEmpty()) {
        onSaveCircuitAs();
    } else {
        saveCircuit(m_currentFilePath);
    }
}

void SchematicEditor::onSaveCircuitAs() {
    QString filePath = QFileDialog::getSaveFileName(this, "Save Circuit",
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        "PicoLab Circuit (*.pclab);;All Files (*)");
    if (!filePath.isEmpty()) {
        saveCircuit(filePath);
    }
}

void SchematicEditor::onUndo() {
    m_scene->undo();
    updateActions();
}

void SchematicEditor::onRedo() {
    m_scene->redo();
    updateActions();
}

void SchematicEditor::onDeleteSelected() {
    m_scene->deleteSelected();
}

void SchematicEditor::onCopy() {
    m_scene->copy();
}

void SchematicEditor::onPaste() {
    QPointF center = m_view->mapToScenePublic(m_view->viewport()->rect().center());
    m_scene->paste(center);
}

void SchematicEditor::onRunDCAnalysis() {
    runDCAnalysis();
}

void SchematicEditor::onRunTransientAnalysis() {
    // Show options dialog
    bool ok;
    double tStop = QInputDialog::getDouble(this, "Transient Analysis",
        "Stop time (s):", 1e-3, 1e-12, 1e6, 6, &ok);
    if (!ok) return;

    double tStep = QInputDialog::getDouble(this, "Transient Analysis",
        "Time step (s):", 1e-6, 1e-12, 1e-3, 6, &ok);
    if (!ok) return;

    TransientAnalysis::Options options;
    options.tStop = tStop;
    options.tStep = tStep;
    options.method = TransientAnalysis::Options::Method::Trapezoidal;

    runTransientAnalysis(options);
}

void SchematicEditor::onRunDRC() {
    runDRC();
}

void SchematicEditor::onZoomIn() {
    m_view->zoomIn();
}

void SchematicEditor::onZoomOut() {
    m_view->zoomOut();
}

void SchematicEditor::onZoomFit() {
    m_view->zoomFit();
}

void SchematicEditor::onZoomReset() {
    m_view->zoomReset();
}

void SchematicEditor::onModeChanged(SchematicScene::Mode mode) {
    m_scene->setMode(mode);
    updateActions();
}

void SchematicEditor::onSelectionChanged() {
    QList<Component*> comps = m_scene->selectedComponents();
    if (comps.size() == 1) {
        m_propertyEditor->setComponent(comps.first());
    } else {
        m_propertyEditor->clear();
    }
    updateActions();
}

void SchematicEditor::onValidationChanged(const QVector<DRCChecker::Violation>& violations) {
    showDRCResults(violations);
}

void SchematicEditor::onComponentDoubleClicked(Component* component) {
    Q_UNUSED(component);
    // Could show a detailed property dialog
}

void SchematicEditor::closeEvent(QCloseEvent* event) {
    if (maybeSave()) {
        event->accept();
    } else {
        event->ignore();
    }
}

void SchematicEditor::updateWindowTitle() {
    QString title = "PicoLab - Schematic Editor";
    if (!m_currentFilePath.isEmpty()) {
        title += " - " + QFileInfo(m_currentFilePath).fileName();
    }
    if (m_modified) {
        title += " *";
    }
    setWindowTitle(title);
}

void SchematicEditor::updateActions() {
    m_actionUndo->setEnabled(m_scene->canUndo());
    m_actionRedo->setEnabled(m_scene->canRedo());
    m_actionDelete->setEnabled(!m_scene->selectedComponents().isEmpty() || !m_scene->selectedWires().isEmpty());
    m_actionCopy->setEnabled(!m_scene->selectedComponents().isEmpty() || !m_scene->selectedWires().isEmpty());
    m_actionPaste->setEnabled(QApplication::clipboard()->mimeData()->hasFormat("application/x-picolab-circuit"));

    m_actionDCAnalysis->setEnabled(m_circuit != nullptr);
    m_actionTransientAnalysis->setEnabled(m_circuit != nullptr);
    m_actionDRC->setEnabled(m_circuit != nullptr);
}

bool SchematicEditor::maybeSave() {
    if (!m_modified) return true;

    QMessageBox::StandardButton ret = QMessageBox::question(this, "Unsaved Changes",
        "The circuit has been modified. Do you want to save your changes?",
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);

    if (ret == QMessageBox::Save) {
        return onSaveCircuit(), true;
    } else if (ret == QMessageBox::Cancel) {
        return false;
    }
    return true;
}

void SchematicEditor::showDCAnalysisResults(const DCAnalysis::Result& result) {
    m_resultsTree->clear();

    // Node voltages
    QTreeWidgetItem* voltages = new QTreeWidgetItem(m_resultsTree);
    voltages->setText(0, "Node Voltages");
    voltages->setFont(0, QFont("", -1, QFont::Bold));

    for (auto it = result.nodeVoltages.constBegin(); it != result.nodeVoltages.constEnd(); ++it) {
        QTreeWidgetItem* item = new QTreeWidgetItem(voltages);
        item->setText(0, it.key());
        item->setText(1, QString("%1 V").arg(it.value(), 0, 'g', 6));
    }

    // Branch currents
    QTreeWidgetItem* currents = new QTreeWidgetItem(m_resultsTree);
    currents->setText(0, "Branch Currents");
    currents->setFont(0, QFont("", -1, QFont::Bold));

    for (auto it = result.branchCurrents.constBegin(); it != result.branchCurrents.constEnd(); ++it) {
        QTreeWidgetItem* item = new QTreeWidgetItem(currents);
        item->setText(0, it.key());
        item->setText(1, QString("%1 A").arg(it.value(), 0, 'g', 6));
    }

    // Powers
    QTreeWidgetItem* powers = new QTreeWidgetItem(m_resultsTree);
    powers->setText(0, "Element Powers");
    powers->setFont(0, QFont("", -1, QFont::Bold));

    for (auto it = result.elementPowers.constBegin(); it != result.elementPowers.constEnd(); ++it) {
        QTreeWidgetItem* item = new QTreeWidgetItem(powers);
        item->setText(0, it.key());
        item->setText(1, QString("%1 W").arg(it.value(), 0, 'g', 6));
    }

    QTreeWidgetItem* total = new QTreeWidgetItem(m_resultsTree);
    total->setText(0, "Total Power");
    total->setFont(0, QFont("", -1, QFont::Bold));
    total->setText(1, QString("%1 W").arg(result.totalPower, 0, 'g', 6));

    m_resultsTree->expandAll();
    m_resultsDock->raise();
}

void SchematicEditor::showTransientResults(const TransientAnalysis::Result& result) {
    m_resultsTree->clear();

    QTreeWidgetItem* info = new QTreeWidgetItem(m_resultsTree);
    info->setText(0, "Simulation Info");
    info->setFont(0, QFont("", -1, QFont::Bold));

    QTreeWidgetItem* steps = new QTreeWidgetItem(info);
    steps->setText(0, "Time Steps");
    steps->setText(1, QString::number(result.timeSteps));

    QTreeWidgetItem* rejected = new QTreeWidgetItem(info);
    rejected->setText(0, "Rejected Steps");
    rejected->setText(1, QString::number(result.rejectedSteps));

    QTreeWidgetItem* simTime = new QTreeWidgetItem(info);
    simTime->setText(0, "Simulation Time");
    simTime->setText(1, QString("%1 ms").arg(result.totalSimTime));

    QTreeWidgetItem* timePoints = new QTreeWidgetItem(m_resultsTree);
    timePoints->setText(0, "Time Points");
    timePoints->setFont(0, QFont("", -1, QFont::Bold));

    for (int i = 0; i < result.timePoints.size(); ++i) {
        QTreeWidgetItem* item = new QTreeWidgetItem(timePoints);
        item->setText(0, QString("t = %1 s").arg(result.timePoints[i], 0, 'g', 6));
    }

    // Node voltages over time
    for (auto it = result.nodeVoltages.constBegin(); it != result.nodeVoltages.constEnd(); ++it) {
        QTreeWidgetItem* node = new QTreeWidgetItem(m_resultsTree);
        node->setText(0, it.key() + " Voltage");
        node->setFont(0, QFont("", -1, QFont::Bold));

        const QVector<double>& voltages = it.value();
        for (int i = 0; i < voltages.size(); ++i) {
            QTreeWidgetItem* item = new QTreeWidgetItem(node);
            item->setText(0, QString("t = %1 s").arg(result.timePoints[i], 0, 'g', 4));
            item->setText(1, QString("%1 V").arg(voltages[i], 0, 'g', 6));
        }
    }

    m_resultsTree->expandAll();
    m_resultsDock->raise();
}

void SchematicEditor::showDRCResults(const QVector<DRCChecker::Violation>& violations) {
    m_drcTree->clear();

    for (const auto& v : violations) {
        QTreeWidgetItem* item = new QTreeWidgetItem(m_drcTree);
        item->setText(0, v.severity == DRCChecker::Severity::Error ? "ERROR" :
                      v.severity == DRCChecker::Severity::Warning ? "WARNING" : "INFO");
        item->setText(1, v.rule == DRCChecker::RuleId::FloatingPin ? "FloatingPin" :
                      v.rule == DRCChecker::RuleId::ShortCircuit ? "ShortCircuit" :
                      v.rule == DRCChecker::RuleId::MissingGround ? "MissingGround" :
                      v.rule == DRCChecker::RuleId::MissingSource ? "MissingSource" :
                      v.rule == DRCChecker::RuleId::OverlappingComponents ? "OverlappingComponents" :
                      v.rule == DRCChecker::RuleId::WireCrossing ? "WireCrossing" : "Other");
        item->setText(2, v.message);
        item->setText(3, v.component ? v.component->id() : "");

        if (v.severity == DRCChecker::Severity::Error) {
            item->setForeground(0, QBrush(Qt::red));
        } else if (v.severity == DRCChecker::Severity::Warning) {
            item->setForeground(0, QBrush(Qt::darkYellow));
        }
    }

    m_drcTree->expandAll();
    if (!violations.isEmpty()) {
        m_drcDock->raise();
    }
}

} // namespace picolab