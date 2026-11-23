#include "schematic_view.h"
#include "schematic_scene.h"

#include <QWheelEvent>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QApplication>

namespace picolab {

SchematicView::SchematicView(SchematicScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent)
    , m_scene(scene)
{
    setRenderHint(QPainter::Antialiasing);
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorUnderMouse);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

SchematicView::~SchematicView() = default;

void SchematicView::zoomIn() {
    setZoomFactor(m_zoomFactor * m_zoomStep);
}

void SchematicView::zoomOut() {
    setZoomFactor(m_zoomFactor / m_zoomStep);
}

void SchematicView::zoomFit() {
    if (scene()->items().isEmpty()) return;

    QRectF bounds = scene()->itemsBoundingRect();
    if (bounds.isEmpty()) return;

    // Add some margin
    bounds.adjust(-50, -50, 50, 50);

    fitInView(bounds, Qt::KeepAspectRatio);
    m_zoomFactor = transform().m11();
    emit zoomChanged(m_zoomFactor);
}

void SchematicView::zoomReset() {
    setZoomFactor(1.0);
}

void SchematicView::setZoomFactor(qreal factor) {
    factor = std::clamp(factor, m_minZoom, m_maxZoom);
    if (qFuzzyCompare(factor, m_zoomFactor)) return;

    m_zoomFactor = factor;
    updateViewTransform();
    emit zoomChanged(m_zoomFactor);
}

void SchematicView::setGridVisible(bool visible) {
    if (m_scene) {
        m_scene->setGridVisible(visible);
    }
}

void SchematicView::setSnapToGrid(bool snap) {
    if (m_scene) {
        m_scene->setSnapToGrid(snap);
    }
}

void SchematicView::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        // Zoom with Ctrl+Wheel
        QPointF scenePos = mapToScene(event->position().toPoint());

        if (event->angleDelta().y() > 0) {
            zoomIn();
        } else {
            zoomOut();
        }

        // Keep the scene position under the mouse
        centerOn(scenePos);
        event->accept();
    } else {
        // Pan with wheel
        QGraphicsView::wheelEvent(event);
    }
}

void SchematicView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton) {
        m_middleButtonPressed = true;
        m_lastPanPos = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
    } else {
        QGraphicsView::mousePressEvent(event);
    }
}

void SchematicView::mouseMoveEvent(QMouseEvent* event) {
    if (m_middleButtonPressed) {
        QPoint delta = event->pos() - m_lastPanPos;
        m_lastPanPos = event->pos();

        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
    } else {
        QGraphicsView::mouseMoveEvent(event);
    }
}

void SchematicView::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::MiddleButton) {
        m_middleButtonPressed = false;
        unsetCursor();
        event->accept();
    } else {
        QGraphicsView::mouseReleaseEvent(event);
    }
}

void SchematicView::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = true;
        if (m_scene) {
            m_scene->setMode(SchematicScene::Mode::Pan);
        }
    } else if (event->key() == Qt::Key_Plus || event->key() == Qt::Key_Equal) {
        if (event->modifiers() & Qt::ControlModifier) {
            zoomIn();
        }
    } else if (event->key() == Qt::Key_Minus) {
        if (event->modifiers() & Qt::ControlModifier) {
            zoomOut();
        }
    } else if (event->key() == Qt::Key_0) {
        if (event->modifiers() & Qt::ControlModifier) {
            zoomReset();
        }
    } else if (event->key() == Qt::Key_F) {
        if (event->modifiers() & Qt::ControlModifier) {
            zoomFit();
        }
    } else {
        QGraphicsView::keyPressEvent(event);
    }
}

void SchematicView::keyReleaseEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spacePressed = false;
        if (m_scene && m_scene->mode() == SchematicScene::Mode::Pan) {
            m_scene->setMode(SchematicScene::Mode::Select);
        }
    } else {
        QGraphicsView::keyReleaseEvent(event);
    }
}

void SchematicView::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
}

void SchematicView::updateViewTransform() {
    QTransform transform;
    transform.scale(m_zoomFactor, m_zoomFactor);
    setTransform(transform);
}

QPointF SchematicView::mapToScene(const QPoint& pos) const {
    return QGraphicsView::mapToScene(pos);
}

} // namespace picolab