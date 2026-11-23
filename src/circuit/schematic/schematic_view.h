#pragma once

#include <QGraphicsView>
#include <QWheelEvent>
#include <QMouseEvent>

#include "schematic_scene.h"

namespace picolab {

class SchematicView : public QGraphicsView {
    Q_OBJECT

public:
    explicit SchematicView(SchematicScene* scene, QWidget* parent = nullptr);
    ~SchematicView() override;

    // Zoom
    void zoomIn();
    void zoomOut();
    void zoomFit();
    void zoomReset();
    qreal zoomFactor() const { return m_zoomFactor; }
    void setZoomFactor(qreal factor);

    // Grid
    void setGridVisible(bool visible);
    void setSnapToGrid(bool snap);

    // Scene access
    SchematicScene* schematicScene() const { return m_scene; }

signals:
    void zoomChanged(qreal factor);

protected:
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void updateViewTransform();
    QPointF mapToScene(const QPoint& pos) const;

public:
    QPointF mapToScenePublic(const QPoint& pos) const { return mapToScene(pos); }

private:
    SchematicScene* m_scene = nullptr;
    qreal m_zoomFactor = 1.0;
    qreal m_minZoom = 0.1;
    qreal m_maxZoom = 10.0;
    qreal m_zoomStep = 1.2;

    bool m_middleButtonPressed = false;
    QPoint m_lastPanPos;
    bool m_spacePressed = false;
};

} // namespace picolab