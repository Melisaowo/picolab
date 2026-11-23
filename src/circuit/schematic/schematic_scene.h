#pragma once

#include <QGraphicsScene>
#include <QMap>
#include <QSet>
#include <QPointF>
#include <QMimeData>

#include "circuit.h"
#include "component.h"
#include "wire.h"
#include "analyzer/drc_checker.h"

namespace picolab {

class SchematicScene : public QGraphicsScene {
    Q_OBJECT

public:
    enum class Mode {
        Select,
        AddComponent,
        DrawWire,
        Pan
    };

    explicit SchematicScene(QObject* parent = nullptr);
    ~SchematicScene() override;

    // Circuit access
    void setCircuit(Circuit* circuit);
    Circuit* circuit() const { return m_circuit; }

    // Mode control
    void setMode(Mode mode);
    Mode mode() const { return m_mode; }

    // Component to add
    void setComponentToAdd(ComponentType type);
    ComponentType componentToAdd() const { return m_componentToAdd; }

    // Grid
    void setGridSize(double size);
    double gridSize() const { return m_gridSize; }
    void setGridVisible(bool visible);
    bool isGridVisible() const { return m_gridVisible; }
    void setSnapToGrid(bool snap);
    bool snapToGrid() const { return m_snapToGrid; }

    // Selection
    QList<Component*> selectedComponents() const;
    QList<Wire*> selectedWires() const;

    // Clipboard
    void copy();
    void paste(const QPointF& pos);
    void cut();
    void deleteSelected();

    // Undo/Redo
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    void clearUndoRedo();

    // Validation
    QVector<DRCChecker::Violation> validate();

    // View update
    void updateGrid();

signals:
    void modeChanged(Mode mode);
    void componentAdded(Component* component);
    void componentRemoved(Component* component);
    void wireAdded(Wire* wire);
    void wireRemoved(Wire* wire);
    void selectionChanged();
    void circuitModified();
    void validationChanged(const QVector<DRCChecker::Violation>& violations);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    // Mode-specific handlers
    void handleSelectPress(QGraphicsSceneMouseEvent* event);
    void handleSelectMove(QGraphicsSceneMouseEvent* event);
    void handleSelectRelease(QGraphicsSceneMouseEvent* event);

    void handleAddComponentPress(QGraphicsSceneMouseEvent* event);
    void handleDrawWirePress(QGraphicsSceneMouseEvent* event);
    void handleDrawWireMove(QGraphicsSceneMouseEvent* event);
    void handleDrawWireRelease(QGraphicsSceneMouseEvent* event);

    void handlePanPress(QGraphicsSceneMouseEvent* event);
    void handlePanMove(QGraphicsSceneMouseEvent* event);
    void handlePanRelease(QGraphicsSceneMouseEvent* event);

    // Helpers
    QPointF snapToGrid(const QPointF& pos) const;
    Component* findComponentAt(const QPointF& pos) const;
    Wire* findWireAt(const QPointF& pos) const;
    Pin* findPinAt(const QPointF& pos, Component*& outComponent) const;
    void startWireDrawing(Pin* pin, Component* component);
    void continueWireDrawing(const QPointF& pos);
    void finishWireDrawing(const QPointF& pos);
    void cancelWireDrawing();
    void addComponentAt(ComponentType type, const QPointF& pos);
    void updateSelection();
    void pushUndoState();
    void applyUndoState(const QByteArray& state);

    // Serialization for undo
    QByteArray serializeCircuit() const;
    void deserializeCircuit(const QByteArray& data);

    // Rubber band for wire drawing
    QGraphicsPathItem* m_rubberBand = nullptr;
    QPainterPath m_wirePath;

    // State
    Circuit* m_circuit = nullptr;
    Mode m_mode = Mode::Select;
    ComponentType m_componentToAdd = ComponentType::Resistor;

    // Grid
    double m_gridSize = 10.0;
    bool m_gridVisible = true;
    bool m_snapToGrid = true;

    // Selection
    QSet<QGraphicsItem*> m_selectedItems;
    QPointF m_selectStartPos;
    QGraphicsRectItem* m_selectionRect = nullptr;

    // Wire drawing
    bool m_drawingWire = false;
    Pin* m_wireStartPin = nullptr;
    Component* m_wireStartComponent = nullptr;
    QString m_wireStartPinName;
    QPointF m_wireLastPos;

    // Pan
    bool m_panning = false;
    QPointF m_panStartPos;
    bool m_spacePressed = false;

    // Undo/Redo
    QVector<QByteArray> m_undoStack;
    QVector<QByteArray> m_redoStack;
    static const int MAX_UNDO_STACK = 50;

    // Validation
    QVector<DRCChecker::Violation> m_lastViolations;
};

} // namespace picolab