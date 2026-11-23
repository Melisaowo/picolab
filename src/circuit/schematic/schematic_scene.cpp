#include "schematic_scene.h"
#include "component.h"
#include "wire.h"
#include "components/resistor.h"
#include "components/capacitor.h"
#include "components/inductor.h"
#include "components/voltage_source.h"
#include "components/current_source.h"
#include "components/ground.h"
#include "components/mcu.h"
#include "circuit.h"
#include "analyzer/drc_checker.h"

#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QGraphicsRectItem>
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QDataStream>
#include <QBuffer>
#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QDebug>
#include <cmath>

namespace picolab {

SchematicScene::SchematicScene(QObject* parent)
    : QGraphicsScene(parent)
{
    setSceneRect(-10000, -10000, 20000, 20000);
    m_selectionRect = new QGraphicsRectItem();
    m_selectionRect->setPen(QPen(Qt::blue, 1, Qt::DashLine));
    m_selectionRect->setBrush(QBrush(QColor(0, 0, 255, 50)));
    m_selectionRect->setVisible(false);
    addItem(m_selectionRect);
}

SchematicScene::~SchematicScene() = default;

void SchematicScene::setCircuit(Circuit* circuit) {
    if (m_circuit == circuit) return;

    if (m_circuit) {
        disconnect(m_circuit, nullptr, this, nullptr);
    }

    m_circuit = circuit;

    if (m_circuit) {
        // Add existing components to scene
        for (Component* comp : m_circuit->components()) {
            addItem(comp);
        }
        // Add existing wires to scene
        for (Wire* wire : m_circuit->wires()) {
            addItem(wire);
        }
        connect(m_circuit, &Circuit::componentAdded, this, &SchematicScene::componentAdded);
        connect(m_circuit, &Circuit::componentRemoved, this, &SchematicScene::componentRemoved);
        connect(m_circuit, &Circuit::wireAdded, this, &SchematicScene::wireAdded);
        connect(m_circuit, &Circuit::wireRemoved, this, &SchematicScene::wireRemoved);
    }

    clearUndoRedo();
    emit circuitModified();
}

void SchematicScene::setMode(Mode mode) {
    if (m_mode == mode) return;

    // Clean up current mode
    if (m_mode == Mode::DrawWire && m_drawingWire) {
        cancelWireDrawing();
    }
    if (m_mode == Mode::Select) {
        m_selectionRect->setVisible(false);
    }

    m_mode = mode;
    emit modeChanged(mode);
}

void SchematicScene::setComponentToAdd(ComponentType type) {
    m_componentToAdd = type;
    if (m_mode != Mode::AddComponent) {
        setMode(Mode::AddComponent);
    }
}

void SchematicScene::setGridSize(double size) {
    m_gridSize = std::max(1.0, size);
    updateGrid();
}

void SchematicScene::setGridVisible(bool visible) {
    m_gridVisible = visible;
    update();
}

void SchematicScene::setSnapToGrid(bool snap) {
    m_snapToGrid = snap;
}

QList<Component*> SchematicScene::selectedComponents() const {
    QList<Component*> result;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* comp = dynamic_cast<Component*>(item)) {
            result.append(comp);
        }
    }
    return result;
}

QList<Wire*> SchematicScene::selectedWires() const {
    QList<Wire*> result;
    for (QGraphicsItem* item : selectedItems()) {
        if (auto* wire = dynamic_cast<Wire*>(item)) {
            result.append(wire);
        }
    }
    return result;
}

void SchematicScene::copy() {
    QList<Component*> comps = selectedComponents();
    QList<Wire*> wires = selectedWires();

    if (comps.isEmpty() && wires.isEmpty()) return;

    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);

    // Serialize selected items
    stream << quint32(comps.size());
    for (Component* comp : comps) {
        comp->serialize(stream);
    }

    stream << quint32(wires.size());
    for (Wire* wire : wires) {
        wire->serialize(stream);
    }

    QMimeData* mime = new QMimeData();
    mime->setData("application/x-picolab-circuit", data);
    QApplication::clipboard()->setMimeData(mime);
}

void SchematicScene::paste(const QPointF& pos) {
    if (!m_circuit) return;

    const QMimeData* mime = QApplication::clipboard()->mimeData();
    if (!mime->hasFormat("application/x-picolab-circuit")) return;

    QByteArray data = mime->data("application/x-picolab-circuit");
    QDataStream stream(&data, QIODevice::ReadOnly);
    stream.setVersion(QDataStream::Qt_6_0);

    pushUndoState();

    quint32 compCount;
    stream >> compCount;
    QMap<QString, QString> oldToNewId;

    for (quint32 i = 0; i < compCount; ++i) {
        std::unique_ptr<Component> compPtr = ComponentFactory::instance().createFromStream(m_circuit, stream);
        if (compPtr) {
            Component* comp = compPtr.release();
            comp->setPos(snapToGrid(pos + QPointF(i * 20, i * 20)));
            m_circuit->addComponent(comp);
            oldToNewId[comp->id()] = comp->id();
        }
    }

    quint32 wireCount;
    stream >> wireCount;
    for (quint32 i = 0; i < wireCount; ++i) {
        Wire* wire = Wire::deserialize(m_circuit, stream, oldToNewId);
        if (wire) {
            m_circuit->addWire(wire);
        }
    }

    emit circuitModified();
}

void SchematicScene::cut() {
    copy();
    deleteSelected();
}

void SchematicScene::deleteSelected() {
    if (!m_circuit) return;

    QList<Component*> comps = selectedComponents();
    QList<Wire*> wires = selectedWires();

    if (comps.isEmpty() && wires.isEmpty()) return;

    pushUndoState();

    for (Wire* wire : wires) {
        m_circuit->removeWire(wire);
    }
    for (Component* comp : comps) {
        m_circuit->removeComponent(comp);
    }

    emit circuitModified();
}

void SchematicScene::undo() {
    if (m_undoStack.isEmpty()) return;

    m_redoStack.push_back(serializeCircuit());
    if (m_redoStack.size() > MAX_UNDO_STACK) {
        m_redoStack.removeFirst();
    }

    QByteArray state = m_undoStack.takeLast();
    deserializeCircuit(state);
    emit circuitModified();
}

void SchematicScene::redo() {
    if (m_redoStack.isEmpty()) return;

    m_undoStack.push_back(serializeCircuit());
    if (m_undoStack.size() > MAX_UNDO_STACK) {
        m_undoStack.removeFirst();
    }

    QByteArray state = m_redoStack.takeLast();
    deserializeCircuit(state);
    emit circuitModified();
}

bool SchematicScene::canUndo() const {
    return !m_undoStack.isEmpty();
}

bool SchematicScene::canRedo() const {
    return !m_redoStack.isEmpty();
}

void SchematicScene::clearUndoRedo() {
    m_undoStack.clear();
    m_redoStack.clear();
}

QVector<DRCChecker::Violation> SchematicScene::validate() {
    if (!m_circuit) return {};

    m_lastViolations = DRCChecker::check(m_circuit);
    emit validationChanged(m_lastViolations);
    return m_lastViolations;
}

void SchematicScene::updateGrid() {
    update();
}

void SchematicScene::mousePressEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
        QGraphicsScene::mousePressEvent(event);
        return;
    }

    switch (m_mode) {
        case Mode::Select:
            handleSelectPress(event);
            break;
        case Mode::AddComponent:
            handleAddComponentPress(event);
            break;
        case Mode::DrawWire:
            handleDrawWirePress(event);
            break;
        case Mode::Pan:
            handlePanPress(event);
            break;
    }
}

void SchematicScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event) {
    switch (m_mode) {
        case Mode::Select:
            handleSelectMove(event);
            break;
        case Mode::DrawWire:
            handleDrawWireMove(event);
            break;
        case Mode::Pan:
            handlePanMove(event);
            break;
        default:
            QGraphicsScene::mouseMoveEvent(event);
            break;
    }
}

void SchematicScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event) {
    if (event->button() != Qt::LeftButton && event->button() != Qt::MiddleButton) {
        QGraphicsScene::mouseReleaseEvent(event);
        return;
    }

    switch (m_mode) {
        case Mode::Select:
            handleSelectRelease(event);
            break;
        case Mode::DrawWire:
            handleDrawWireRelease(event);
            break;
        case Mode::Pan:
            handlePanRelease(event);
            break;
        default:
            QGraphicsScene::mouseReleaseEvent(event);
            break;
    }
}

void SchematicScene::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space) {
        m_spacePressed = true;
        if (m_mode != Mode::Pan) {
            setMode(Mode::Pan);
        }
    } else if (event->key() == Qt::Key_Escape) {
        if (m_drawingWire) {
            cancelWireDrawing();
        } else if (m_mode == Mode::AddComponent) {
            setMode(Mode::Select);
        } else {
            clearSelection();
        }
    } else if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        deleteSelected();
    } else if (event->matches(QKeySequence::Copy)) {
        copy();
    } else if (event->matches(QKeySequence::Paste)) {
        // Paste at view center or cursor position
        QPointF pastePos = views().isEmpty() ? QPointF(0, 0) : views().first()->mapToScene(views().first()->viewport()->rect().center());
        paste(snapToGrid(pastePos));
    } else if (event->matches(QKeySequence::Cut)) {
        cut();
    } else if (event->matches(QKeySequence::Undo)) {
        undo();
    } else if (event->matches(QKeySequence::Redo)) {
        redo();
    } else {
        QGraphicsScene::keyPressEvent(event);
    }
}

void SchematicScene::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space) {
        m_spacePressed = false;
        if (m_mode == Mode::Pan) {
            setMode(Mode::Select);
        }
    } else {
        QGraphicsScene::keyReleaseEvent(event);
    }
}

void SchematicScene::drawBackground(QPainter* painter, const QRectF& rect) {
    QGraphicsScene::drawBackground(painter, rect);

    if (!m_gridVisible) return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);

    // Grid lines
    QPen gridPen(QColor(200, 200, 200), 0.5);
    painter->setPen(gridPen);

    double left = std::floor(rect.left() / m_gridSize) * m_gridSize;
    double top = std::floor(rect.top() / m_gridSize) * m_gridSize;
    double right = std::ceil(rect.right() / m_gridSize) * m_gridSize;
    double bottom = std::ceil(rect.bottom() / m_gridSize) * m_gridSize;

    // Vertical lines
    for (double x = left; x <= right; x += m_gridSize) {
        painter->drawLine(QPointF(x, top), QPointF(x, bottom));
    }

    // Horizontal lines
    for (double y = top; y <= bottom; y += m_gridSize) {
        painter->drawLine(QPointF(left, y), QPointF(right, y));
    }

    // Major grid (every 5th line)
    QPen majorPen(QColor(180, 180, 180), 1.0);
    painter->setPen(majorPen);

    double majorGrid = m_gridSize * 5;
    double majorLeft = std::floor(rect.left() / majorGrid) * majorGrid;
    double majorTop = std::floor(rect.top() / majorGrid) * majorGrid;
    double majorRight = std::ceil(rect.right() / majorGrid) * majorGrid;
    double majorBottom = std::ceil(rect.bottom() / majorGrid) * majorGrid;

    for (double x = majorLeft; x <= majorRight; x += majorGrid) {
        painter->drawLine(QPointF(x, majorTop), QPointF(x, majorBottom));
    }
    for (double y = majorTop; y <= majorBottom; y += majorGrid) {
        painter->drawLine(QPointF(majorLeft, y), QPointF(majorRight, y));
    }

    painter->restore();
}

QPointF SchematicScene::snapToGrid(const QPointF& pos) const {
    if (!m_snapToGrid) return pos;

    double x = std::round(pos.x() / m_gridSize) * m_gridSize;
    double y = std::round(pos.y() / m_gridSize) * m_gridSize;
    return QPointF(x, y);
}

Component* SchematicScene::findComponentAt(const QPointF& pos) const {
    QList<QGraphicsItem*> items = QGraphicsScene::items(QRectF(pos, pos));
    for (QGraphicsItem* item : items) {
        if (auto* comp = dynamic_cast<Component*>(item)) {
            return comp;
        }
    }
    return nullptr;
}

Wire* SchematicScene::findWireAt(const QPointF& pos) const {
    QList<QGraphicsItem*> items = QGraphicsScene::items(QRectF(pos, pos));
    for (QGraphicsItem* item : items) {
        if (auto* wire = dynamic_cast<Wire*>(item)) {
            return wire;
        }
    }
    return nullptr;
}

Pin* SchematicScene::findPinAt(const QPointF& pos, Component*& outComponent) const {
    Component* comp = findComponentAt(pos);
    if (!comp) return nullptr;

    for (int i = 0; i < comp->pinCount(); ++i) {
        Pin* pin = comp->pin(i);
        if (pin) {
            QPointF pinPos = comp->pinGlobalPos(*pin);
            if (QLineF(pinPos, pos).length() < m_gridSize * 0.5) {
                outComponent = comp;
                return pin;
            }
        }
    }
    return nullptr;
}

void SchematicScene::handleSelectPress(QGraphicsSceneMouseEvent* event) {
    QGraphicsItem* item = itemAt(event->scenePos(), QTransform());

    if (item) {
        // Clicked on an item
        if (event->modifiers() & Qt::ControlModifier) {
            item->setSelected(!item->isSelected());
        } else if (!item->isSelected()) {
            clearSelection();
            item->setSelected(true);
        }
        m_selectStartPos = event->scenePos();
    } else {
        // Clicked on empty space - start rubber band selection
        if (!(event->modifiers() & Qt::ControlModifier)) {
            clearSelection();
        }
        m_selectStartPos = event->scenePos();
        m_selectionRect->setRect(QRectF(m_selectStartPos, m_selectStartPos));
        m_selectionRect->setVisible(true);
    }
}

void SchematicScene::handleSelectMove(QGraphicsSceneMouseEvent* event) {
    if (m_selectionRect->isVisible()) {
        // Update rubber band
        QRectF rect(m_selectStartPos, event->scenePos());
        rect = rect.normalized();
        m_selectionRect->setRect(rect);

        // Select items in rect
        QList<QGraphicsItem*> itemsInRect = QGraphicsScene::items(rect, Qt::ContainsItemShape);
        for (QGraphicsItem* item : itemsInRect) {
            if (dynamic_cast<Component*>(item) || dynamic_cast<Wire*>(item)) {
                item->setSelected(true);
            }
        }
    }
}

void SchematicScene::handleSelectRelease(QGraphicsSceneMouseEvent* event) {
    if (m_selectionRect->isVisible()) {
        m_selectionRect->setVisible(false);
    }
    updateSelection();
}

void SchematicScene::handleAddComponentPress(QGraphicsSceneMouseEvent* event) {
    if (!m_circuit) return;

    QPointF pos = snapToGrid(event->scenePos());
    addComponentAt(m_componentToAdd, pos);
    setMode(Mode::Select);
}

void SchematicScene::handleDrawWirePress(QGraphicsSceneMouseEvent* event) {
    Component* comp = nullptr;
    Pin* pin = findPinAt(event->scenePos(), comp);

    if (pin && comp) {
        startWireDrawing(pin, comp);
    }
}

void SchematicScene::handleDrawWireMove(QGraphicsSceneMouseEvent* event) {
    if (m_drawingWire) {
        continueWireDrawing(event->scenePos());
    }
}

void SchematicScene::handleDrawWireRelease(QGraphicsSceneMouseEvent* event) {
    if (m_drawingWire) {
        finishWireDrawing(event->scenePos());
    }
}

void SchematicScene::handlePanPress(QGraphicsSceneMouseEvent* event) {
    if (event->button() == Qt::MiddleButton || m_spacePressed) {
        m_panning = true;
        m_panStartPos = event->screenPos();
        if (!views().isEmpty()) {
            views().first()->setCursor(Qt::ClosedHandCursor);
        }
    }
}

void SchematicScene::handlePanMove(QGraphicsSceneMouseEvent* event) {
    if (m_panning) {
        QPointF delta = event->screenPos() - m_panStartPos;
        QPointF newCenter = views().first()->mapToScene(views().first()->viewport()->rect().center()) - delta;
        for (QGraphicsView* view : views()) {
            view->centerOn(newCenter);
        }
        m_panStartPos = event->screenPos();
    }
}

void SchematicScene::handlePanRelease(QGraphicsSceneMouseEvent* event) {
    if (m_panning) {
        m_panning = false;
        if (!views().isEmpty()) {
            views().first()->unsetCursor();
        }
    }
}

void SchematicScene::startWireDrawing(Pin* pin, Component* component) {
    m_drawingWire = true;
    m_wireStartPin = pin;
    m_wireStartComponent = component;
    m_wireStartPinName = pin->name;
    m_wireLastPos = component->pinGlobalPos(*pin);

    m_rubberBand = new QGraphicsPathItem();
    m_rubberBand->setPen(QPen(Qt::blue, 2, Qt::DashLine));
    addItem(m_rubberBand);

    m_wirePath = QPainterPath(m_wireLastPos);
    m_rubberBand->setPath(m_wirePath);
}

void SchematicScene::continueWireDrawing(const QPointF& pos) {
    if (!m_rubberBand) return;

    m_wireLastPos = pos;
    m_wirePath = QPainterPath(m_wireStartComponent->pinGlobalPos(*m_wireStartPin));
    m_wirePath.lineTo(m_wireLastPos);
    m_rubberBand->setPath(m_wirePath);
}

void SchematicScene::finishWireDrawing(const QPointF& pos) {
    if (!m_circuit || !m_drawingWire) {
        cancelWireDrawing();
        return;
    }

    Component* endComp = nullptr;
    Pin* endPin = findPinAt(pos, endComp);

    if (endPin && endComp && endComp != m_wireStartComponent) {
        // Create wire
        Wire* wire = new Wire(m_wireStartComponent, m_wireStartPinName,
                              endComp, endPin->name);
        m_circuit->addWire(wire);
        emit wireAdded(wire);
    }

    cancelWireDrawing();
    setMode(Mode::Select);
}

void SchematicScene::cancelWireDrawing() {
    if (m_rubberBand) {
        removeItem(m_rubberBand);
        delete m_rubberBand;
        m_rubberBand = nullptr;
    }
    m_drawingWire = false;
    m_wireStartPin = nullptr;
    m_wireStartComponent = nullptr;
    m_wireStartPinName.clear();
}

void SchematicScene::addComponentAt(ComponentType type, const QPointF& pos) {
    if (!m_circuit) return;

    pushUndoState();

    std::unique_ptr<Component> compPtr = ComponentFactory::instance().create(type, m_circuit);
    if (compPtr) {
        Component* comp = compPtr.release();
        comp->setPos(pos);
        m_circuit->addComponent(comp);
        emit componentAdded(comp);
        emit circuitModified();
    }
}

void SchematicScene::updateSelection() {
    QList<Component*> comps = selectedComponents();
    QList<Wire*> wires = selectedWires();
    emit selectionChanged();
}

void SchematicScene::pushUndoState() {
    if (!m_circuit) return;

    m_undoStack.push_back(serializeCircuit());
    if (m_undoStack.size() > MAX_UNDO_STACK) {
        m_undoStack.removeFirst();
    }
    m_redoStack.clear();
}

QByteArray SchematicScene::serializeCircuit() const {
    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);

    if (!m_circuit) return data;

    const auto& comps = m_circuit->components();
    stream << quint32(comps.size());
    for (Component* comp : comps) {
        comp->serialize(stream);
    }

    const auto& wires = m_circuit->wires();
    stream << quint32(wires.size());
    for (Wire* wire : wires) {
        wire->serialize(stream);
    }

    return data;
}

void SchematicScene::deserializeCircuit(const QByteArray& data) {
    if (!m_circuit) return;

    QDataStream stream(data);
    stream.setVersion(QDataStream::Qt_6_0);

    // Clear current circuit
    while (!m_circuit->components().isEmpty()) {
        m_circuit->removeComponent(m_circuit->components().first());
    }
    while (!m_circuit->wires().isEmpty()) {
        m_circuit->removeWire(m_circuit->wires().first());
    }

    quint32 compCount;
    stream >> compCount;
    QMap<QString, QString> oldToNewId;

    for (quint32 i = 0; i < compCount; ++i) {
        std::unique_ptr<Component> compPtr = ComponentFactory::instance().createFromStream(m_circuit, stream);
        if (compPtr) {
            Component* comp = compPtr.release();
            oldToNewId[comp->id()] = comp->id();
        }
    }

    quint32 wireCount;
    stream >> wireCount;
    for (quint32 i = 0; i < wireCount; ++i) {
        Wire* wire = Wire::deserialize(m_circuit, stream, oldToNewId);
        if (wire) {
            m_circuit->addWire(wire);
        }
    }
}

} // namespace picolab